"""P0100 (B0190): the game's inflate is zlib 1.4's, behind the callers' inlined inflateInit2_ and inflateEnd.

The exe is patched the way the loader does it (a jump at the entry of inflateReset and inflate into the enhanced DLL),
so the exe's own callers run with the replacement inside:
- Com_DecompressWithZLib (raw deflate, 8 KB window) returns the same length and output as before, for every compression
  level and strategy, and refuses the same bad messages;
- a driver steps a stream the way the callers do (their inlined setup, reset, calls with small pieces of input and
  output, a second reset, the inlined end), and after every call the result, the counts, adler and the output are what
  the original gives, for raw and zlib streams;
- damaged and cut-off streams: the replacement refuses every one the original refuses, and never writes past the
  output it was given;
- memory: every block the callers allocate is freed once, through the stream's own functions.
"""
import random
import struct
import zlib

import symbols
import unicorn.x86_const as X
import x64_driver
from harness import OBJECTS, SCRATCH

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0100"

# compiled once for Windows x64: position-independent code at DRIVER, told everything through its arguments
DRIVER_SOURCE = r"""
typedef unsigned char u8; typedef unsigned int u32; typedef unsigned long long u64;
typedef struct { u8 *next_in; u32 avail_in, total_in; u8 *next_out; u32 avail_out, total_out; const char *msg;
                 u8 *state; u8 *(*zalloc)(void *, u32, u32); void (*zfree)(void *, void *); void *opaque;
                 int data_type; u32 adler; u32 reserved; } Stream;
typedef struct { u32 in, out; int flush; int reset; } Step;            /* bytes offered to this call */
typedef struct { int result; u32 used, made, total_in, total_out, adler; } Seen;
typedef struct { int (*reset)(Stream *); int (*inflate)(Stream *, int); u8 *heap; u8 *input; u8 *output;
                 int bits; int steps; Step *step; Seen *seen; u32 *log; } Job;
static u8 *Alloc(void *opaque, u32 n, u32 size) {
    Job *j = opaque; u8 *p = j->heap; u32 bytes = (n * size + 31) & ~15u;
    for (u32 i = 0; i < bytes; i++) p[i] = 0xA5;                       /* zlib may not count on zeroed memory */
    j->heap += bytes; j->log[++j->log[0]] = (u32)(u64)p; return p;
}
static void Free(void *opaque, void *p) { Job *j = opaque; j->log[++j->log[0]] = (u32)(u64)p | 1; }
int Drive(Job *j) {
    Stream s;
    for (u32 i = 0; i < sizeof s; i++) ((volatile u8 *)&s)[i] = 0;
    s.zalloc = Alloc; s.zfree = Free; s.opaque = j;
    u8 *state = Alloc(j, 1, 0x2548);                                   /* inflateInit2_, as the callers inline it */
    s.state = state;
    *(int *)(state + 8) = j->bits > 0; *(u32 *)(state + 0x28) = j->bits < 0 ? -j->bits : j->bits;
    *(u64 *)(state + 0x38) = 0;
    if (j->reset(&s)) return -100;
    s.next_in = j->input; s.next_out = j->output;
    for (int i = 0; i < j->steps; i++) {
        Step *t = &j->step[i]; Seen *r = &j->seen[i];
        if (t->reset) { if (j->reset(&s)) return -101; s.next_in = j->input; }
        u8 *in = s.next_in, *out = s.next_out;
        s.avail_in = t->in; s.avail_out = t->out;
        r->result = j->inflate(&s, t->flush);
        r->used = (u32)(s.next_in - in); r->made = (u32)(s.next_out - out);
        r->total_in = s.total_in; r->total_out = s.total_out; r->adler = s.adler;
    }
    if (*(u64 *)(state + 0x38)) Free(j, *(void **)(state + 0x38));     /* inflateEnd, inlined */
    Free(j, state);
    return 0;
}
"""
DRIVER, JOB, STEPS = OBJECTS, OBJECTS + 0x1000, OBJECTS + 0x1100  # inputs: rolled back after the call, unlike
# what w.alloc gives, where everything read back is


class Patched:
    """The exe with the loader's jumps at the replaced functions."""
    def __init__(self, ctx):
        self.ctx = ctx

    def __enter__(self):
        mu = self.ctx.m.mu
        self.saved = []
        for name in ("inflateReset", "inflate"):
            va = symbols.resolve(self.ctx.build, name)[0]
            self.saved.append((va, bytes(mu.mem_read(va, 14))))
            mu.mem_write(va, b"\xff\x25\0\0\0\0" + struct.pack("<Q", self.ctx.enhanced(name)))
            mu.ctl_remove_cache(va, va + 14)

    def __exit__(self, *exc):
        mu = self.ctx.m.mu
        for va, code in self.saved:
            mu.mem_write(va, code)
            mu.ctl_remove_cache(va, va + 14)


def drive(ctx, data, bits, steps, out_size, enhanced):
    code, entry = x64_driver.build(DRIVER_SOURCE, "Drive")
    name = ctx.enhanced if enhanced else lambda n: symbols.resolve(ctx.build, n)[0]
    n = len(steps)
    guard = 64

    def setup(w):
        w.write(DRIVER, code)
        w.write(STEPS, b"".join(struct.pack("<IIii", *s) for s in steps))
        heap = w.alloc(bytes(0x18000))
        source = w.alloc(data + b"\xEE" * 16)
        output = w.alloc(b"\xCC" * (out_size + guard))
        setup.output, setup.seen, setup.log = output, w.alloc(bytes(24 * n)), w.alloc(bytes(4 * 64))
        w.write(JOB, struct.pack("<QQQQQiiQQQ", name("inflateReset"), name("inflate"), heap, source, output, bits, n,
                                 STEPS, setup.seen, setup.log))
    result = ctx.m.call(DRIVER + entry, [JOB], "int", setup)
    assert result[0] == 0, result[0]
    mu = ctx.m.mu
    seen = [struct.unpack_from("<iIIIII", mu.mem_read(setup.seen, 24 * n), 24 * i) for i in range(n)]
    output = bytes(mu.mem_read(setup.output, out_size + guard))
    assert output[out_size:] == b"\xCC" * guard, "wrote past the output"
    count = struct.unpack("<I", mu.mem_read(setup.log, 4))[0]
    log = struct.unpack(f"<{count}I", mu.mem_read(setup.log + 4, 4 * count))
    allocated, freed = [p for p in log if not p & 1], [p & ~1 for p in log if p & 1]
    assert allocated, "nothing was logged"
    assert sorted(allocated) == sorted(freed), f"allocated {allocated}, freed {freed}"
    return seen, output[:out_size]


def deflate(data, bits, level=9, strategy=0):
    c = zlib.compressobj(level, zlib.DEFLATED, bits, 8, strategy)
    return c.compress(data) + c.flush()


def samples():
    rnd = random.Random(1)
    words = [bytes(rnd.randrange(97, 123) for _ in range(rnd.randrange(2, 9))) for _ in range(60)]
    text = b" ".join(rnd.choice(words) for _ in range(2500))
    return {"empty": b"", "one": b"x", "text": text, "zeros": bytes(9000), "noise": rnd.randbytes(3000),
            "far": rnd.randbytes(700) + bytes(7000) + text[:300] + rnd.randbytes(700)}


class Heap:
    """malloc and free for the exe's zcalloc and zcfree: blocks from SCRATCH, every one freed once."""
    def __init__(self, ctx):
        self.at, self.live = SCRATCH + 0x20000, set()

        def malloc(m, mu):
            size = mu.reg_read(X.UC_X86_REG_RCX)
            self.live.add(self.at)
            m.program_write(self.at, b"\xA5" * size)
            mu.reg_write(X.UC_X86_REG_RAX, self.at)
            self.at += (size + 31) & ~15

        def free(m, mu):
            self.live.remove(mu.reg_read(X.UC_X86_REG_RCX))
        ctx.imports({"api-ms-win-crt-heap-l1-1-0.dll!malloc": (malloc, 1), "api-ms-win-crt-heap-l1-1-0.dll!free": (free, 1)})


def check_message_decompression(ctx):
    """The exe's Com_DecompressWithZLib with the replacement inside."""
    va = ctx.original("Com_DecompressWithZLib")
    n = 0
    for name, plain in samples().items():
        for level, strategy in ((1, 0), (9, 0), (6, 4), (6, 2), (0, 0)):
            packed = deflate(plain, -13, level, strategy)
            for data, room in ((packed, len(plain) + 8), (packed, max(len(plain) - 1, 1)), (packed[:-3], len(plain) + 8),
                               (packed + b"tail", len(plain) + 8)):
                args = [bytes(data) or b"\0", len(data), bytearray(b"\xcc" * (room + 16)), room]
                heap = Heap(ctx)
                want = ctx.m.call(va, args, "int")
                assert not heap.live
                heap, ran, base = Heap(ctx), set(), ctx.enhanced("inflate")
                with Patched(ctx):
                    got = ctx.m.call(va, args, "int", cover=(ran, base, base + 1))
                assert ran, "the replacement didn't run"
                assert not heap.live, "not freed"
                assert not isinstance(got[0], str), (name, got[0])
                assert got[0] == want[0], (name, level, strategy, got[0], want[0])
                if want[0]:
                    assert got[1][1] == want[1][1] and got[1][1][:want[0]] == plain
                assert got[1][1][room:] == b"\xcc" * 16, "wrote past the output"
                n += 1
    assert n == 120


def check_steps_match(ctx):
    rnd = random.Random(2)
    for name, plain in samples().items():
        for bits in (-13, -15, 15, 9 if name != "empty" else 15):
            data = deflate(plain, bits)
            steps = [[len(data), len(plain) + 5, 2, 0]]
            runs = [steps, [[len(data), len(plain) + 5, 4, 0]]]
            # split input, whole output; then the stream again after a reset
            cut = rnd.randrange(len(data) + 1)
            runs.append([[cut, len(plain), 2, 0], [len(data) - cut, len(plain), 2, 0]])
            runs.append([[len(data), len(plain) + 5, 2, 0], [len(data), len(plain) + 5, 2, 1]])
            for steps in runs:
                room = sum(s[1] for s in steps)
                want, out = drive(ctx, data, bits, steps, room, False)
                got, out2 = drive(ctx, data, bits, steps, room, True)
                assert got == want, (name, bits, steps, got, want)
                assert out == out2, (name, bits, steps)
                if len(steps) == 1:  # the whole stream in one call: ends, with every byte counted
                    assert want[0][0] == 1 and want[0][3:5] == (len(data), len(plain)), (name, bits, want)
                assert out.startswith(plain) or len(steps) == 2


def check_small_pieces(ctx):
    """Many small calls. Where a call stops inside the data is the library's choice; the result is not."""
    rnd = random.Random(3)
    for name in ("text", "far", "zeros"):
        plain = samples()[name]
        for bits in (-13, 15):
            data = deflate(plain, bits)
            for biggest in (300, 1500):
                for enhanced in (False, True):
                    # input is offered in full each time; the output in pieces, as a caller with a small buffer does
                    steps, left = [], len(plain)
                    while left:
                        o = min(left, rnd.randrange(1, biggest * 2)) if len(steps) < 80 else left
                        steps.append([len(data), o, 0, 0])
                        left -= o
                    seen, out = drive(ctx, data + bytes(len(data)), bits, steps, len(plain), enhanced)
                    assert out == plain, (name, bits, biggest, enhanced)


def check_damaged_streams(ctx):
    rnd = random.Random(4)
    refused = accepted = 0
    for name in ("text", "far", "noise"):
        plain = samples()[name][:4000]
        for bits in (-13, 15):
            good = deflate(plain, bits)
            for _ in range(40):
                bad = bytearray(good)
                for _ in range(rnd.randrange(1, 4)):
                    bad[rnd.randrange(len(bad) if rnd.random() < .5 else min(len(bad), 60))] ^= 1 << rnd.randrange(8)
                if rnd.random() < .2:
                    del bad[rnd.randrange(len(bad)):]
                steps = [[len(bad), len(plain) + 50, 4, 0]]
                want, out = drive(ctx, bytes(bad), bits, steps, len(plain) + 50, False)
                got, out2 = drive(ctx, bytes(bad), bits, steps, len(plain) + 50, True)
                assert (got[0][0] == 1) == (want[0][0] == 1), (name, bits, got, want)
                if want[0][0] == 1:
                    assert (got, out2) == (want, out)
                    accepted += 1
                refused += want[0][0] == -3 and got[0][0] == -3
    assert refused > 100 and accepted, (refused, accepted)


def check_null_arguments(ctx):
    for name, args in (("inflateReset", [0]), ("inflate", [0, 0])):
        assert ctx.m.call(ctx.enhanced(name), args, "int")[0] == -2


CHECKS = [check_message_decompression, check_steps_match, check_small_pieces, check_damaged_streams,
          check_null_arguments]
