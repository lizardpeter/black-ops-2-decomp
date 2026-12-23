"""P0143: the game compresses with zlib 1.4's deflate.

The exe's own Com_CompressWithZLib runs with its three deflate functions as they are, and jumping to the DLL's as the
loader makes them:
- what comes out unpacks to what went in, with a zlib of the test's own (raw deflate, 8 KB window);
- it is never larger than the original's, and fits wherever the original's did;
- too little room: 0, as before, and nothing written past it; and every block of memory is freed once.
"""
import random
import struct
import zlib

import test_inflate
import unicorn.x86_const as X

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0143"
COMPRESS = {"t6mp_msstore": 0x14039DAB0, "t6zm_msstore": 0x14039DD50}
NAMES = ("deflateInit_", "deflate", "deflateEnd")
AREA, AREA_SIZE = 0x76000000, 0x200000  # mapped on first use, not rolled back after a call
HEAP = AREA + 0x100000


def compress(ctx, enhanced, data, room):
    mu, live, state = ctx.m.mu, {}, [HEAP]
    if not any(low <= AREA <= high for low, high, _ in mu.mem_regions()):
        mu.mem_map(AREA, AREA_SIZE)

    def malloc(m, mu):
        size = mu.reg_read(X.UC_X86_REG_RCX)
        at, state[0] = state[0], state[0] + size + 47 & ~15
        assert state[0] < AREA + AREA_SIZE
        mu.mem_write(at, b"\xA5" * size + b"\xEE" * 16)
        live[at] = size
        mu.reg_write(X.UC_X86_REG_RAX, at)

    def free(m, mu):
        at = mu.reg_read(X.UC_X86_REG_RCX)
        if at:
            assert bytes(mu.mem_read(at + live.pop(at), 16)) == b"\xEE" * 16, "wrote past the end of a block"
    heap = "api-ms-win-crt-heap-l1-1-0.dll!"
    ctx.imports({heap + "malloc": (malloc, 1), heap + "free": (free, 1)})
    entered, old = [], [(ctx.original(n), bytes(mu.mem_read(ctx.original(n), 14))) for n in NAMES]
    for (va, _), name in zip(old, NAMES):
        if enhanced:  # the loader's jump
            mu.mem_write(va, b"\xFF\x25\0\0\0\0" + struct.pack("<Q", ctx.enhanced(name)))
        mu.ctl_remove_cache(va, va + 14)
    mu.mem_write(AREA, data)
    out = AREA + 0x80000
    mu.mem_write(out, b"\xCC" * (room + 64))
    got = ctx.m.call(COMPRESS[ctx.build], [AREA, len(data), out, room], "int", limit=0,
                     at={ctx.enhanced(n): lambda mu: entered.append(1) for n in NAMES})
    for va, code in old:
        mu.mem_write(va, code)
        mu.ctl_remove_cache(va, va + 14)
    assert not isinstance(got[0], str), got[0]
    assert len(entered) == (3 if enhanced else 0), ("the wrong zlib ran", entered)
    assert not live, "memory kept"
    result = bytes(mu.mem_read(out, room + 64))
    assert result[room:] == b"\xCC" * 64, "wrote past the output"
    return result[:got[0]]


def samples():
    rnd = random.Random(143)
    some = dict(test_inflate.samples())
    some["long"] = some["text"] * 3 + rnd.randbytes(5000) + bytes(20000)
    some["records"] = b"".join(struct.pack("<IHHf", i, rnd.randrange(9), 0, i / 7) for i in range(1500))
    for n in (1, 2, 3, 40, 127, 128, 129, 1000):
        some[f"noise {n}"] = rnd.randbytes(n)
    return some


def check_unpacks_to_the_same(ctx):
    for name, data in samples().items():
        if not data:
            continue
        room = len(data) + 1000
        old, new = (compress(ctx, e, data, room) for e in (False, True))
        assert old and zlib.decompress(old, -13) == data, (name, "original")
        assert new and zlib.decompress(new, -13) == data, name
        assert len(new) <= len(old), (name, len(data), len(old), len(new))


def check_too_little_room(ctx):
    data = samples()["text"][:4000]
    full = {e: len(compress(ctx, e, data, 8000)) for e in (False, True)}
    for enhanced in (False, True):
        n = full[enhanced]
        # the original wants one byte more than it uses
        fits = {room: len(compress(ctx, enhanced, data, room)) for room in (1, 10, n // 2, n - 1, n, n + 1, n + 8)}
        assert not any(fits[r] for r in (1, 10, n // 2, n - 1)) and fits[n + 1] == n, (enhanced, n, fits)
        assert not enhanced or fits[n] == n


CHECKS = [check_unpacks_to_the_same, check_too_little_room]
