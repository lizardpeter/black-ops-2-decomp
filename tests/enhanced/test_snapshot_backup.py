"""P0171: the client keeps 128 snapshots (Store MP and ZM; enhanced/client/snapshot_backup.cpp).

The exe's own function that makes the client's memory runs before and after the change, with its hunk's allocator
recording: the original keeps 8 in a local game and 16 in another's; changed, 128 in both, with every buffer asked for
as many times larger and every count the client goes by to match. The first two allocations aren't snapshots and stay.
"""
import struct

from unicorn import x86_const as x86

import symbols
from harness import OBJECTS
from test_game_tick import apply, changed, setup_imports

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0171"
PLACES = {
    "t6mp_msstore": dict(COUNT=0x1401ADCB1, MAKE=0x1401ADC20, CLIENTS=0x140E61BF8, SCHEMES=0x140A55FA0),
    "t6zm_msstore": dict(COUNT=0x1401B0B71, MAKE=0x1401B0AE0, CLIENTS=0x140E5FC78, SCHEMES=0x140A53FA0),
}
# a snapshot's part of each buffer, in the order they are asked for; `m` is the most clients
EACH = lambda m: [12, 0x2A48, 200 * 0xF8, m * 0x120, 0xC80, 0x80]


def make(ctx, place, memory, clients, flags):
    asked = []
    schemes, = struct.unpack("<Q", bytes(ctx.m.mu.mem_read(place["SCHEMES"] + 0x18, 8)))

    def allocate(mu):
        asked.append(mu.reg_read(x86.UC_X86_REG_RDX) & 0xFFFFFFFF)
        # the first is clientActive_t itself, which is written to; the others only need to be told apart
        mu.reg_write(x86.UC_X86_REG_RAX, OBJECTS + 0x1000 if len(asked) == 1 else 0x500000000 + len(asked) * 0x10000000)
    hooks = {schemes: allocate}
    code = bytes(ctx.m.mu.mem_read(place["MAKE"], 0x240))
    at = code.index(b"\xE8", code.index(b"\x33\xD2")) if b"\x33\xD2" in code else code.rindex(b"\xE8")
    memset = place["MAKE"] + at + 5 + struct.unpack_from("<i", code, at + 1)[0]
    hooks[memset] = lambda mu: None

    def setup(w):
        apply(w, memory)
        w.write(OBJECTS, struct.pack("<i", 0))  # the hunk: its kind
    got = ctx.m.call(place["MAKE"], [OBJECTS, 0, clients, flags], "void", setup, hooks)
    assert not (isinstance(got[0], str) and got[0]), got[0]
    out = {**memory, **got[2]}
    client = b"".join(out.get(OBJECTS + 0x1000 + i, b"\0") or b"\0" for i in range(0x58))
    return asked, client


def check_backup(ctx):
    place = PLACES[ctx.build]
    setup_imports(ctx)
    got = ctx.m.call(ctx.enhanced("CL_KeepMoreSnapshots"), [], "void", lambda w: None, ctx.hooks({}))
    assert not (isinstance(got[0], str) and got[0]), got[0]
    patched = got[2]
    assert changed(ctx, patched) <= set(range(place["COUNT"], place["COUNT"] + 8)) and changed(ctx, patched)
    for memory, counts in (({}, (16, 8)), (patched, (128, 128))):
        for local, count in enumerate(counts):
            for clients in (1, 8, 18):
                asked, client = make(ctx, place, memory, clients, local)
                assert asked[:2] == [0x8A400, 0x35AC0], [hex(a) for a in asked]
                assert asked[2:] == [count * n for n in EACH(clients)], (count, asked)
                snapshots, mask = struct.unpack_from("<ii", client, 0x50)
                assert (snapshots, mask) == (count, count - 1)
                assert struct.unpack_from("<ii", client, 0x08) == (count, count)
                assert struct.unpack_from("<ii", client, 0x18) == (count * 200, count * 200)
                assert struct.unpack_from("<ii", client, 0x28) == (count * clients, count * clients)
                assert struct.unpack_from("<ii", client, 0x38) == (count * 32, count * 32)


CHECKS = [check_backup]
