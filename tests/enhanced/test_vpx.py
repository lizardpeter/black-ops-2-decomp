"""P0141: movies and the video stream use libvpx 1.17.0.

A small program calls the exe's nine libvpx functions the way the game does, once as they are (1.1.0) and once jumping to
the DLL's, as the loader makes them. The films are made with either version's encoder and played with both.
- the settings the game starts from are the same bytes, and every mistake gets the same answer;
- a film plays with exactly the same pictures from both decoders, whichever encoder made it;
- a damaged film: every call returns, and nothing outside the pictures and the codec's own memory is touched;
- the current functions give the caller back the registers Windows says they must; 1.1.0's do not (bugs.tsv B0203).
"""
import math
import random
import struct

import unicorn.x86_const as X
import x64_driver
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0141"

DRIVER_SOURCE = r"""
typedef unsigned char u8; typedef unsigned u32; typedef unsigned long long u64;
typedef struct { u8 b[0x38]; } Context;
typedef struct { int fmt; u32 w, h, dw, dh, xs, ys; u8 *planes[4]; int stride[4], bps; void *more[4]; } Image;
typedef struct { int kind; u8 *data; u64 size, pts; u32 duration, flags; u8 more[0x60]; } Packet;
_Static_assert(sizeof(Image) == 0x78 && sizeof(Packet) == 0x88, "1.1.0's");
typedef struct {
    int (*open)(Context *, void *, u32 *, int, int), (*decode)(Context *, u8 *, u32, void *, int);
    Image *(*picture)(Context *, void **); int (*close)(Context *), (*control)(Context *, int, int);
    int (*settings)(void *, u32 *, int), (*start)(Context *, void *, u32 *, int, int);
    int (*encode)(Context *, Image *, u64, u32, int, u32); Packet *(*packet)(Context *, void **);
    void *decoder; void *(*encoder)(void);
    u32 w, h, frames, overshoot; u8 *film, *pictures; u32 *sizes; int *errors; u32 count, bytes, shown, keys, lost;
} Job;
/* f(a, b, c, d, 0, 1) with all bits set in xmm6 to xmm15; notes in *lost which of them come back changed */
static u64 Call(void *f, void *a, void *b, u64 c, u64 d, u32 *lost) {
    register u64 c_ __asm__("r8") = c, d_ __asm__("r9") = d; u64 r; u8 after[160] __attribute__((aligned(16))); u8 *to = after;
    __asm__ volatile("movq %%rsp, %%rbx\n subq $64, %%rsp\n andq $-16, %%rsp\n movq $0, 32(%%rsp)\n movq $1, 40(%%rsp)\n"
        "pcmpeqd %%xmm6, %%xmm6\n movdqa %%xmm6, %%xmm7\n movdqa %%xmm6, %%xmm8\n movdqa %%xmm6, %%xmm9\n movdqa %%xmm6, %%xmm10\n"
        "movdqa %%xmm6, %%xmm11\n movdqa %%xmm6, %%xmm12\n movdqa %%xmm6, %%xmm13\n movdqa %%xmm6, %%xmm14\n movdqa %%xmm6, %%xmm15\n"
        "callq *%%rax\n movq %%rbx, %%rsp\n"
        "movdqa %%xmm6, (%%rsi)\n movdqa %%xmm7, 16(%%rsi)\n movdqa %%xmm8, 32(%%rsi)\n movdqa %%xmm9, 48(%%rsi)\n movdqa %%xmm10, 64(%%rsi)\n"
        "movdqa %%xmm11, 80(%%rsi)\n movdqa %%xmm12, 96(%%rsi)\n movdqa %%xmm13, 112(%%rsi)\n movdqa %%xmm14, 128(%%rsi)\n movdqa %%xmm15, 144(%%rsi)\n"
        : "=a"(r), "+c"(a), "+d"(b), "+r"(c_), "+r"(d_) : "0"(f), "S"(to) : "rbx", "r10", "r11", "memory", "cc", "xmm0", "xmm1", "xmm2",
          "xmm3", "xmm4", "xmm5", "xmm6", "xmm7", "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14", "xmm15");
    for (int i = 0; i < 160; i++) if (after[i] != 0xFF) *lost |= 1 << (6 + i / 16);
    return r;
}
int Settings(Job *j) { return j->settings(j->encoder(), (u32 *)j->film, 0); }
int Mistakes(Job *j) {
    Context c; u32 cfg[62], size[3] = {1, 64, 64}; void *it = 0; int *e = j->errors, n = 0;
    for (int i = 0; i < 0x38; i++) c.b[i] = 0;
    e[n++] = j->close(&c); e[n++] = j->decode(&c, j->film, 10, 0, 0); e[n++] = j->control(&c, 26, 1);
    e[n++] = j->open(&c, j->decoder, size, 0, 4); e[n++] = j->open(&c, 0, size, 0, 5); e[n++] = j->open(&c, j->encoder(), size, 0, 5);
    e[n++] = j->open(&c, j->decoder, size, 0, 5); e[n++] = j->decode(&c, 0, 10, 0, 0); e[n++] = j->decode(&c, j->film, 0, 0, 0);
    e[n++] = j->picture(&c, &it) != 0; e[n++] = j->close(&c); e[n++] = j->close(&c); e[n++] = j->close(0);
    e[n++] = j->settings(j->decoder, cfg, 0); e[n++] = j->settings(j->encoder(), cfg, 1); e[n++] = j->settings(j->encoder(), 0, 0);
    j->settings(j->encoder(), cfg, 0); cfg[1] = 0; cfg[3] = cfg[4] = 64;
    e[n++] = j->start(&c, j->encoder(), cfg, 0, 5); e[n++] = j->start(&c, j->decoder, cfg, 0, 6); e[n++] = j->start(&c, j->encoder(), 0, 0, 6);
    cfg[3] = 0; e[n++] = j->start(&c, j->encoder(), cfg, 0, 6); cfg[3] = 64; e[n++] = j->start(&c, j->encoder(), cfg, 0, 6);
    for (int id = 14; id < 27; id++) if (id == 14 || id > 20 && id < 24 || id == 26)
        for (int v = 0; v < 18; v += 3) e[n++] = j->control(&c, id, v);
    e[n++] = j->control(&c, 0, 1); e[n++] = j->control(&c, 99, 1);
    Image im = {0x105}; e[n++] = j->encode(&c, &im, 0, 33, 0, 1); im.fmt = 0x104; im.dw = im.dh = 32; e[n++] = j->encode(&c, &im, 0, 33, 0, 1);
    e[n++] = j->encode(&c, &im, 0, 0, 0, 1); e[n++] = j->close(&c);
    return n;
}
static u32 noise = 77;
static __inline__ u32 rnd(u32 *s) { *s ^= *s << 13; *s ^= *s >> 17; return *s ^= *s << 5; }
int Film(Job *j) {
    Context c; u32 cfg[62], s = 77, w = j->w, h = j->h, cw = (w + 1) / 2, ch = (h + 1) / 2; int r;
    for (int i = 0; i < 0x38; i++) c.b[i] = 0;
    if (j->settings(j->encoder(), cfg, 0)) return -1;
    /* as the game's settings */
    cfg[0] = cfg[1] = cfg[2] = cfg[7] = cfg[8] = cfg[9] = 0; cfg[3] = w; cfg[4] = h; cfg[5] = 1; cfg[6] = 1000; cfg[14] = 1; cfg[20] = 400;
    cfg[24] = j->overshoot; cfg[31] = 1; cfg[32] = 0; cfg[33] = 9999;
    if ((r = j->start(&c, j->encoder(), cfg, 0, 6))) return -100 - r;
    j->control(&c, 26, 0); j->control(&c, 14, 0); j->control(&c, 21, 0); j->control(&c, 22, 3); j->control(&c, 23, 3);
    Image im = {0x104, w, h, w, h, 1, 1, {j->pictures, j->pictures + w * h, j->pictures + w * h + cw * ch}, {w, cw, cw}, 12};
    for (u32 f = 0; f < j->frames; f++) {
        for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++)
            im.planes[0][y * w + x] = ((x * 3 + f * 5) ^ (y * 2)) / 2 + ((x + f * 3) / 12 + y / 12 & 1 ? 90 : 20) + (rnd(&s) & 3);
        for (u32 i = 0; i < cw * ch * 2; i++) im.planes[1][i] = 118 + ((i + f * 7) / 16 & 31);
        if ((r = Call(j->encode, &c, &im, 5000 + f * 33, 33, &j->lost))) return -200 - r;
        void *it = 0; Packet *p;
        while ((p = j->packet(&c, &it))) {
            if (p->kind) continue;
            if (p->pts != 5000 + f * 33 || p->duration != 33) return -300;
            for (u64 i = 0; i < p->size; i++) j->film[j->bytes++] = p->data[i];
            j->sizes[j->count++] = p->size; j->keys += p->flags & 1;
        }
    }
    return j->close(&c);
}
int Show(Job *j) {
    Context c; u32 size[3] = {1, j->w, j->h}, at = 0; u8 *out = j->pictures;
    for (int i = 0; i < 0x38; i++) c.b[i] = 0;
    if (j->open(&c, j->decoder, size, 0, 5)) return -1;
    for (u32 f = 0; f < j->count; f++) {
        j->errors[f] = Call(j->decode, &c, j->film + at, j->sizes[f], 0, &j->lost); at += j->sizes[f];
        void *it = 0; Image *im = j->picture(&c, &it);
        if (!im) continue;
        if (im->dw > 256 || im->dh > 256 || im->fmt != 0x102 && im->fmt != 0x104) return -2;
        for (int p = 0; p < 3; p++) for (u32 y = 0; y < (p ? (im->dh + 1) / 2 : im->dh); y++)
            for (u32 x = 0; x < (p ? (im->dw + 1) / 2 : im->dw); x++) *out++ = im->planes[p][(int)y * im->stride[p] + x];
        j->shown++;
    }
    j->bytes = out - j->pictures;
    return j->close(&c);
}
int Run(Job *j, int what) { return what == 0 ? Settings(j) : what == 1 ? Mistakes(j) : what == 2 ? Film(j) : Show(j); }
"""

NAMES = ("vpx_codec_dec_init_ver", "vpx_codec_decode", "vpx_codec_get_frame", "vpx_codec_destroy", "vpx_codec_control_",
         "vpx_codec_enc_config_default", "vpx_codec_enc_init_ver", "vpx_codec_encode", "vpx_codec_get_cx_data")
# the VP8 decoder's table, vpx_codec_vp8_cx, and the WebM code's own calloc and free (from a heap the game makes)
EXE = {"t6mp_msstore": (0x1408AC6C0, 0x140006E20, 0x1404910D0, 0x140491050),
       "t6zm_msstore": (0x1408AA6C0, 0x140006E20, 0x140491DC0, 0x140491D40)}
# mapped on first use, not rolled back after a call; nothing is mapped after the pictures or the codecs' memory
AREA, AREA_SIZE, HEAP, HEAP_SIZE = 0x68000000, 0x400000, 0x6A000000, 0x2000000
JOB, SIZES, ERRORS, FILM, PICTURES = AREA, AREA + 0x1000, AREA + 0x4000, AREA + 0x10000, AREA + 0x100000
CRT = "api-ms-win-crt-"
SAVED = [getattr(X, f"UC_X86_REG_XMM{i}") for i in range(6, 16)]
KEPT = [X.UC_X86_REG_RBX, X.UC_X86_REG_RBP, X.UC_X86_REG_RSI, X.UC_X86_REG_RDI, X.UC_X86_REG_R12, X.UC_X86_REG_R13,
        X.UC_X86_REG_R14, X.UC_X86_REG_R15] + SAVED
SETTINGS, MISTAKES, FILMING, SHOWING = range(4)


class Run:
    def __init__(self, ctx, enhanced, what, w=0, h=0, frames=0, film=(), overshoot=100):
        mu = ctx.m.mu
        if not any(low <= AREA <= high for low, high, _ in mu.mem_regions()):
            mu.mem_map(AREA, AREA_SIZE)
            mu.mem_map(HEAP, HEAP_SIZE)
        self.at, self.live = HEAP, {}

        def allocate(size, fill=b"\0"):
            assert self.at + size + 64 < HEAP + HEAP_SIZE, "out of memory"
            mu.mem_write(self.at, fill * size + b"\xEE" * 32)  # bytes after it nobody may change
            self.live[self.at] = size
            self.at += size + 32 + 15 & ~15
            return self.at - (size + 32 + 15 & ~15)

        def free(at):
            if at:
                size = self.live.pop(at)  # a block freed twice, or never handed out, is a KeyError
                assert bytes(mu.mem_read(at + size, 32)) == b"\xEE" * 32, "wrote past the end of a block"
            return 0

        def reg(r):
            return mu.reg_read(r)

        def answer(fn):
            return lambda m, mu: mu.reg_write(X.UC_X86_REG_RAX, fn())
        jumps = {}

        def setjmp():
            sp = reg(X.UC_X86_REG_RSP)
            jumps[reg(X.UC_X86_REG_RCX)] = sp, bytes(mu.mem_read(sp, 8)), [reg(r) for r in KEPT]
            return 0

        def longjmp(m, mu):
            sp, back, kept = jumps[reg(X.UC_X86_REG_RCX)]
            value = reg(X.UC_X86_REG_RDX) & 0xFFFFFFFF
            mu.mem_write(sp, back)
            for r, v in zip(KEPT, kept):
                mu.reg_write(r, v)
            mu.reg_write(X.UC_X86_REG_RSP, sp)
            mu.reg_write(X.UC_X86_REG_RAX, value or 1)

        def clock(m, mu):
            self.time += 1000
            mu.mem_write(reg(X.UC_X86_REG_RCX), struct.pack("<q", self.time))
            mu.reg_write(X.UC_X86_REG_RAX, 1)

        def frequency(m, mu):
            mu.mem_write(reg(X.UC_X86_REG_RCX), struct.pack("<q", 10000000))
            mu.reg_write(X.UC_X86_REG_RAX, 1)

        def math_of(fn):
            def model(m, mu):
                a, b = (struct.unpack("<d", struct.pack("<Q", reg(r) & (1 << 64) - 1))[0] for r in (X.UC_X86_REG_XMM0, X.UC_X86_REG_XMM1))
                mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", fn(a, b)))[0])
            return model, 0
        self.time = 0
        heap, rcx, rdx = CRT + "heap-l1-1-0.dll!", X.UC_X86_REG_RCX, X.UC_X86_REG_RDX
        ctx.imports({
            heap + "malloc": (answer(lambda: allocate(reg(rcx), b"\xA5")), 1),
            heap + "calloc": (answer(lambda: allocate(reg(rcx) * reg(rdx))), 2), heap + "free": (answer(lambda: free(reg(rcx))), 1),
            "vcruntime140.dll!__intrinsic_setjmp": (answer(setjmp), 2), "vcruntime140.dll!longjmp": (longjmp, 2),
            CRT + "environment-l1-1-0.dll!getenv": (answer(lambda: 0), 1),
            CRT + "stdio-l1-1-0.dll!__stdio_common_vsprintf": (answer(lambda: 0), 7),
            **{CRT + f"math-l1-1-0.dll!{name}": math_of(fn) for name, fn in (
                ("floor", lambda a, b: float(math.floor(a))), ("sqrt", lambda a, b: math.sqrt(a)), ("pow", math.pow),
                ("log", lambda a, b: math.log(a)), ("log10", lambda a, b: math.log10(a)), ("exp", lambda a, b: math.exp(a)))},
            "kernel32.dll!GetModuleHandleW": (answer(lambda: 0x7FF800000000), 1), "kernel32.dll!GetProcAddress": (answer(lambda: 0), 2),
            **{f"kernel32.dll!{name}": (answer(lambda: 1), 1) for name in (
                "InitializeCriticalSection", "EnterCriticalSection", "LeaveCriticalSection", "DeleteCriticalSection")},
            "kernel32.dll!Sleep": (answer(lambda: 0), 1),
            "kernel32.dll!GetSystemInfo": (lambda m, mu: mu.mem_write(reg(rcx), struct.pack("<IIQQQIIIHH", 9, 4096, 0, 0, 15, 4, 0, 0, 6, 0)), 1),
            "kernel32.dll!QueryPerformanceCounter": (clock, 1), "kernel32.dll!QueryPerformanceFrequency": (frequency, 1)})
        decoder, encoder, own_calloc, own_free = EXE[ctx.build]
        code, entry = x64_driver.build(DRIVER_SOURCE, "Run", 0x4000)
        entered = []

        def setup(w_):
            w_.code(OBJECTS, code)
            for name in NAMES if enhanced else ():  # the loader's jump
                w_.write(ctx.original(name), b"\xFF\x25\0\0\0\0" + struct.pack("<Q", ctx.enhanced(name)))
            mu.mem_write(AREA, bytes(AREA_SIZE))
            mu.mem_write(FILM, b"".join(film))
            mu.mem_write(SIZES, struct.pack(f"<{len(film)}I", *map(len, film)))
            mu.mem_write(JOB, struct.pack("<11Q4I4Q5I", *map(ctx.original, NAMES), decoder, encoder, w, h, frames, overshoot,
                                          FILM, PICTURES, SIZES, ERRORS, len(film), 0, 0, 0, 0))

        def forget_code():  # the emulator keeps running what it translated before the jumps were written, or undone
            for name in NAMES:
                mu.ctl_remove_cache(ctx.original(name), ctx.original(name) + 16)
        forget_code()
        result = ctx.m.call(OBJECTS + entry, [JOB, what], "int", setup, limit=0,
                            fakes={own_calloc: lambda mu: allocate(reg(rcx)), own_free: lambda mu: free(reg(rcx))},
                            at={ctx.enhanced(n): lambda mu: entered.append(1) for n in NAMES})
        forget_code()
        assert bool(entered) == enhanced, ("the wrong library ran", enhanced, what, result[0])
        assert not isinstance(result[0], str), result[0]
        self.result = result[0]
        for at, size in self.live.items():
            assert bytes(mu.mem_read(at + size, 32)) == b"\xEE" * 32, "wrote past the end of a block"
        count, size, self.shown, self.keys, lost = struct.unpack("<5I", mu.mem_read(JOB + 11 * 8 + 16 + 32, 20))
        self.registers_lost = [f"xmm{i}" for i in range(6, 16) if lost >> i & 1]
        self.errors = struct.unpack("<200i", mu.mem_read(ERRORS, 800))
        if what == SETTINGS:
            self.settings = bytes(mu.mem_read(FILM, 0x100))
        elif what == FILMING:
            data, sizes, self.film = bytes(mu.mem_read(FILM, size)), struct.unpack(f"<{count}I", mu.mem_read(SIZES, count * 4)), []
            for n in sizes:
                self.film.append(data[:n])
                data = data[n:]
        elif what == SHOWING:
            self.pictures = bytes(mu.mem_read(PICTURES, size))


def check_settings_and_mistakes(ctx):
    old, new = (Run(ctx, e, SETTINGS) for e in (False, True))
    assert old.result == new.result == 0 and old.settings == new.settings, "the settings to start from"
    assert old.settings[12:20] == struct.pack("<II", 320, 240)
    old, new = (Run(ctx, e, MISTAKES) for e in (False, True))
    assert old.result == new.result > 50, (old.result, new.result)
    different = [(i, a, b) for i, (a, b) in enumerate(zip(old.errors[:old.result], new.errors)) if a != b]
    assert not different, f"(call, 1.1.0's answer, 1.17.0's): {different}"
    assert not new.live, "a codec that was closed kept memory"


def check_same_pictures(ctx):
    for w, h, frames in ((64, 48, 6), (35, 51, 5), (128, 96, 4)):
        for enhanced_encoder in (False, True):
            made = Run(ctx, enhanced_encoder, FILMING, w, h, frames, overshoot=1000)  # 1.1.0's limit, over 1.17.0's
            assert made.result == 0 and len(made.film) == frames and made.keys == 1, (w, h, enhanced_encoder, made.result, made.keys)
            assert not (enhanced_encoder and made.live), "the encoder kept memory"
            old, new = (Run(ctx, e, SHOWING, w, h, film=made.film) for e in (False, True))
            assert old.result == new.result == 0 and old.shown == new.shown == frames and not any(new.errors)
            assert len(new.pictures) == frames * (w * h + (w + 1) // 2 * ((h + 1) // 2) * 2)
            assert old.pictures == new.pictures, (w, h, enhanced_encoder)
            assert not new.live, "the decoder kept memory"


def check_damaged_films(ctx):
    rnd, good, refused = random.Random(141), Run(ctx, True, FILMING, 64, 48, 6).film, 0
    for i in range(40):
        film = [bytearray(f) for f in good]
        for f in rnd.sample(film, 2):
            if i % 4 == 0:
                del f[rnd.randrange(1, len(f)):]
            elif i % 4 == 1:  # the header: size, partitions
                f[rnd.randrange(min(10, len(f)))] = rnd.randrange(256)
            else:
                for _ in range(rnd.randrange(1, 8)):
                    f[rnd.randrange(len(f))] = rnd.randrange(256)
        if film[0][3:6] == good[0][3:6]:  # still 64 by 48: a larger picture would not fit this test's memory
            film[0][6:10] = good[0][6:10]
        show = Run(ctx, True, SHOWING, 64, 48, film=[bytes(f) for f in film])
        assert show.result == 0 and not show.live, (i, show.result, len(show.live))
        refused += sum(map(bool, show.errors))
    assert refused > 5, refused


def check_registers(ctx):
    made = [Run(ctx, e, FILMING, 64, 48, 3) for e in (False, True)]
    shown = [Run(ctx, e, SHOWING, 176, 144, film=Run(ctx, True, FILMING, 176, 144, 6).film) for e in (False, True)]
    assert not made[1].registers_lost + shown[1].registers_lost, (made[1].registers_lost, shown[1].registers_lost)
    assert made[0].registers_lost and shown[0].registers_lost, (made[0].registers_lost, shown[0].registers_lost)  # B0203


CHECKS = [check_settings_and_mistakes, check_same_pictures, check_damaged_films, check_registers]
