"""P0140: the key exchange between players runs on libtomcrypt 1.18.2 and libtommath 1.3.0.

DemonWare's own class (bdECCKey::init, exportKey, generateSharedSecret, the exe's) runs around both versions; for the
enhanced run the exe's five libtomcrypt functions jump to the DLL's, as the loader makes them. The random bytes are the
test's, so a run can be repeated and its private key is known. A P-224 of the test's own checks the results.
- a key and a secret are the right ones, and the original and the enhanced agree on a secret in both directions;
- a key takes the room the game has for one, 0x28 bytes, and what follows it stays;
- keys that are damaged, off the curve, out of range or private are refused, and nothing is leaked;
- keys with lengths that wrap around in 32 bits are refused by both.
"""
import hashlib
import random
import struct

import unicorn.x86_const as X
import x64_driver
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0140"

LIBRARY = ("ecc_make_key", "ecc_export", "ecc_import", "ecc_free", "ecc_shared_secret")
# bdECCKey::init, exportKey, generateSharedSecret; DemonWare's log
CLASS = {"t6mp_msstore": (0x14080F790, 0x14080F430, 0x14080F540, 0x1407D0300),
         "t6zm_msstore": (0x14080D280, 0x14080CF20, 0x14080D030, 0x1407CDE40)}
# libtomcrypt 1.17's ltc_mp and the libtommath descriptor it is set to, which the game does at startup
NUMBERS = {"t6mp_msstore": (0x1444F5840, 0x1408D1360), "t6zm_msstore": (0x1444F38A0, 0x1408CF360)}
# DemonWare's allocator, set by the game: allocate, free, reallocate
ALLOCATOR = {"t6mp_msstore": 0x140D55E88, "t6zm_msstore": 0x140D53F08}

DRIVER_SOURCE = r"""
typedef unsigned char u8; typedef unsigned int u32;
typedef struct { int ready, pad; u8 key[0x28], after[16]; } Key;
typedef struct { u8 (*init)(Key *); u8 (*export)(Key *, u8 *, u32 *); u8 (*secret)(Key *, u8 *, u32, u8 *, u32);
                 u8 *theirs; u32 count, made, exported, size; Key key; u8 ours[100]; } Job;
/* `theirs` is `count` keys of 100 bytes, each answered with a byte and 24 or more of secret in its place */
int Exchange(Job *j) {
    for (int k = 0; k < 16; k++) j->key.after[k] = 0x5A;
    j->made = j->init(&j->key); if (!j->made) return 1;
    j->size = 100; j->exported = j->export(&j->key, j->ours, &j->size);
    for (u32 i = 0; i < j->count; i++) {
        u8 out[28]; for (int k = 0; k < 28; k++) out[k] = 0xEE;
        u8 *at = j->theirs + 100 * i; u8 good = j->secret(&j->key, at, 100, out, 28);
        at[0] = good; for (int k = 0; k < 28; k++) at[1 + k] = out[k];
    }
    return 0;
}
"""
AREA, AREA_SIZE = 0x70000000, 0x400000  # mapped on first use, and not rolled back after a call: results, then the heap
JOB, KEYS, HEAP = AREA, AREA + 0x1000, AREA + 0x10000
JOB_SIZE = 8 * 4 + 16 + 0x40 + 100

P = 2 ** 224 - 2 ** 96 + 1
N = 0xFFFFFFFFFFFFFFFFFFFFFFFFFFFF16A2E0B8F03E13DD29455C5C2A3D
CURVE_B = 0xB4050A850C04B3ABF54132565044B0B7D7BFD8BA270B39432355FFB4
G = (0xB70E0CBD6BB4BF7F321390B94A03C1D356C21122343280D6115C1D21, 0xBD376388B5F723FB4C22DFE6CD4375A05A07476444D5819985007E34)


def add(p, q):
    if p is None or q is None:
        return p or q
    if p[0] == q[0]:
        if (p[1] + q[1]) % P == 0:
            return None
        slope = (3 * p[0] * p[0] - 3) * pow(2 * p[1], -1, P)
    else:
        slope = (q[1] - p[1]) * pow(q[0] - p[0], -1, P)
    x = (slope * slope - p[0] - q[0]) % P
    return x, (slope * (p[0] - x) - p[1]) % P


def times(k, p):
    out = None
    while k:
        if k & 1:
            out = add(out, p)
        p, k = add(p, p), k >> 1
    return out


def on_curve(x, y):
    return (y * y - x * x * x + 3 * x - CURVE_B) % P == 0


def der(tag, body):
    size = bytes([len(body)]) if len(body) < 128 else bytes([0x81, len(body)])
    return bytes([tag]) + size + body


def number(v):
    return der(2, v.to_bytes(v.bit_length() // 8 + 1, "big", signed=True))


def packet(x, y, size=28, private=None, flags=None):
    """A key as ecc_export writes it, and as the game sends it: 100 bytes, zeros after it."""
    bits = b"\x07" + (bytes([0x80]) if private is not None else b"\0") if flags is None else flags
    body = der(3, bits) + number(size) + number(x) + number(y) + (b"" if private is None else number(private))
    return der(0x30, body).ljust(100, b"\0")


def exchange(ctx, enhanced, seed, theirs):
    """(the private key if the enhanced made it, our packet, [(accepted, secret)] for each of `theirs`)"""
    mu, live, drawn, entered = ctx.m.mu, {}, [], []
    if not any(low <= AREA <= high for low, high, _ in mu.mem_regions()):
        mu.mem_map(AREA, AREA_SIZE)
    at, spare = [HEAP], {}
    reg = lambda r: mu.reg_read(r)

    def random_bytes(m, mu):
        size = reg(X.UC_X86_REG_R8) & 0xFFFFFFFF
        data = hashlib.shake_128(f"{seed} {len(drawn)}".encode()).digest(size)
        drawn.append(data)
        m.program_write(reg(X.UC_X86_REG_RDX), data)
        mu.reg_write(X.UC_X86_REG_RAX, 0)

    def give(mu, size, fill):
        if spare.get(size):
            where = spare[size].pop()
        else:
            where = at[0]
            at[0] += size + 47 & ~15
            assert at[0] < AREA + AREA_SIZE, "out of the test's memory"
        mu.mem_write(where, fill * size)
        mu.reg_write(X.UC_X86_REG_RAX, where)
        live[where] = size

    def realloc(m, mu):
        old, size = reg(X.UC_X86_REG_RCX), reg(X.UC_X86_REG_RDX)
        kept = bytes(mu.mem_read(old, min(size, live.pop(old)))) if old else b""
        give(mu, size, b"\xA5")
        mu.mem_write(reg(X.UC_X86_REG_RAX), kept)

    def free(m, mu):
        if reg(X.UC_X86_REG_RCX):
            where = reg(X.UC_X86_REG_RCX)
            spare.setdefault(live[where], []).append(where)
            del live[where]  # fails for what isn't allocated, or is freed twice

    def compare(m, mu):
        n = reg(X.UC_X86_REG_R8)
        a, b = bytes(mu.mem_read(reg(X.UC_X86_REG_RCX), n)), bytes(mu.mem_read(reg(X.UC_X86_REG_RDX), n))
        mu.reg_write(X.UC_X86_REG_RAX, ((a > b) - (a < b)) & 0xFFFFFFFF)

    def nothing(m, mu):
        mu.reg_write(X.UC_X86_REG_RAX, 0)
    crt = "vcruntime140.dll!"
    heap = "api-ms-win-crt-heap-l1-1-0.dll!"
    ctx.imports({"bcrypt.dll!BCryptGenRandom": (random_bytes, 4), "bcrypt.dll!BCryptOpenAlgorithmProvider": (nothing, 4),
                 "bcrypt.dll!BCryptCloseAlgorithmProvider": (nothing, 2),
                 **{f"kernel32.dll!{n}CriticalSection": (nothing, 1) for n in ("Enter", "Leave", "Initialize", "Delete")},
                 "kernel32.dll!SetCriticalSectionSpinCount": (nothing, 2), "kernel32.dll!GetLastError": (nothing, 0),
                 "kernel32.dll!InitializeCriticalSectionAndSpinCount": (nothing, 2),
                 crt + "memcmp": (compare, 3),
                 heap + "malloc": (lambda m, mu: give(mu, reg(X.UC_X86_REG_RCX), b"\xA5"), 1),
                 heap + "calloc": (lambda m, mu: give(mu, reg(X.UC_X86_REG_RCX) * reg(X.UC_X86_REG_RDX), b"\0"), 2),
                 heap + "realloc": (realloc, 2), heap + "free": (free, 1)})
    code, entry = x64_driver.build(DRIVER_SOURCE, "Exchange")
    *functions, log = CLASS[ctx.build]
    seen = {}

    def forget():
        for name in LIBRARY:
            mu.ctl_remove_cache(ctx.original(name), ctx.original(name) + 16)

    def setup(w):
        w.code(OBJECTS, code)
        for name in LIBRARY if enhanced else ():
            w.write(ctx.original(name), b"\xFF\x25\0\0\0\0" + struct.pack("<Q", ctx.enhanced(name)))
        w.write(ALLOCATOR[ctx.build], struct.pack("<3Q", *(ctx.m.import_stub(heap + n) for n in ("malloc", "free", "realloc"))))
        numbers, descriptor = NUMBERS[ctx.build]
        w.write(numbers, bytes(mu.mem_read(descriptor, 0x1D0)))
        mu.mem_write(KEYS, b"".join(theirs))
        mu.mem_write(JOB, struct.pack("<4QI", *functions, KEYS, len(theirs)).ljust(JOB_SIZE, b"\0"))
    forget()
    result = ctx.m.call(OBJECTS + entry, [JOB], "int", setup, {log: lambda mu: 0}, limit=0,
                        at={ctx.enhanced("ecc_make_key"): lambda mu: (entered.append(1), seen.update(live))})
    forget()
    assert result[0] == 0, result[0]
    assert bool(entered) == enhanced, "the wrong library ran"
    job = bytes(mu.mem_read(JOB, JOB_SIZE))
    assert struct.unpack_from("<4I", job, 32)[1:] == (1, 1, 100), struct.unpack_from("<4I", job, 32)
    assert job[96:112] == b"\x5A" * 16, "written past the key: " + job[96:112].hex()
    answers = [bytes(mu.mem_read(KEYS + 100 * i, 29)) for i in range(len(theirs))]
    if enhanced:  # what is left is the key's own four numbers, a structure and its digits each
        assert len(live) - len(seen) == 8, len(live) - len(seen)
    private = int.from_bytes(drawn[-1], "big") % N if enhanced else None
    return private, job[-100:], [(a[0], a[1:]) for a in answers]


def check_right_keys_and_secrets(ctx):
    rnd = random.Random(140)
    for seed in range(3):
        peers = [rnd.randrange(1, N) for _ in range(3)] + [1, 2, N - 1]
        points = [times(k, G) for k in peers]
        private, ours, answers = exchange(ctx, True, seed, [packet(*p) for p in points])
        public = times(private, G)
        assert ours == packet(*public), (seed, ours.hex())
        for point, answer in zip(points, answers):
            assert answer == (1, times(private, point)[0].to_bytes(28, "big")), (seed, point)


def check_agrees_with_the_original(ctx):
    for seed in range(2):
        _, old_key, _ = exchange(ctx, False, f"old {seed}", [])
        _, new_key, (from_old,) = exchange(ctx, True, f"new {seed}", [old_key])
        _, again, (from_new,) = exchange(ctx, False, f"old {seed}", [new_key])
        assert again == old_key and old_key != new_key
        assert from_old[0] == from_new[0] == 1 and from_old[1] == from_new[1] and len(set(from_old[1])) > 8, (from_old, from_new)


def read(data):
    """The (x, y) of a key the game may accept, or None."""
    if data[2:9] != b"\x03\x02\x07\0\x02\x01\x1C":
        return None
    try:
        at, out = 9, []
        for _ in range(2):
            size = data[at + 1]
            out.append(int.from_bytes(data[at + 2:at + 2 + size], "big", signed=True))
            at += 2 + size
    except IndexError:
        return None
    x, y = out
    return (x, y) if 0 <= x < P and 0 <= y < P and on_curve(x, y) and data == packet(x, y) else None


def wrapping(good):
    """Keys with a length near 4 GB, which added to a position in 32 bits comes out small (der_lengths.c)."""
    out = []
    for end in (0xFF, 0xFA, 0xF8, 0xF0):
        size = b"\x84\xFF\xFF\xFF" + bytes([end])
        out += [b"\x30" + size + good[2:96], good[:3] + size + good[4:96], good[:7] + size + good[8:96],
                good[:10] + size + good[11:96], good[:10] + size + good[15:]]
    return out


def check_lengths_that_wrap(ctx):
    """1.18.2 alone read on to the end of memory for one of these; the original refuses them all."""
    keys = wrapping(packet(*times(12345, G)))
    for enhanced in (False, True):
        _, _, answers = exchange(ctx, enhanced, "wrap", keys)
        assert all(a == (0, b"\xEE" * 28) for a in answers), (enhanced, answers)


def check_bad_keys_are_refused(ctx):
    rnd = random.Random(141)
    x, y = times(rnd.randrange(1, N), G)
    good = packet(x, y)
    bad = [bytes(100), b"\xFF" * 100, packet(x, y ^ 1), packet(0, 0), packet(x + P, y), packet(x, y + P), packet(x - P, y),
           packet(x, y, size=24), packet(x, y, size=0), packet(x, y, size=2 ** 31), packet(x, y, private=5),
           packet(x, y, flags=b"\0")]
    bad += wrapping(good)
    for _ in range(150):
        p = bytearray(good)
        for _ in range(rnd.randrange(1, 4)):
            p[rnd.randrange(len(good) if rnd.random() < .5 else 12)] = rnd.randrange(256)
        bad.append(bytes(p))
    bad += [good[:n].ljust(100, b"\0") for n in range(0, 66, 5)]
    bad += [bytes(rnd.randrange(256) for _ in range(100)) for _ in range(40)]
    private, _, answers = exchange(ctx, True, "bad", bad + [good])
    assert answers[-1] == (1, times(private, (x, y))[0].to_bytes(28, "big"))  # still works after all of them
    refused = 0
    for data, (accepted, secret) in zip(bad, answers):
        point = read(data)
        if point is None:
            assert not accepted and secret == b"\xEE" * 28, data.hex()
            refused += 1
        else:
            assert accepted and secret == times(private, point)[0].to_bytes(28, "big"), data.hex()
    assert refused > 150, refused


CHECKS = [check_right_keys_and_secrets, check_agrees_with_the_original, check_lengths_that_wrap,
          check_bad_keys_are_refused]
