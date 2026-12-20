"""P0062: PartyMigrate_ClientRead bounds its nominee list and drops truncated lists (B0144).

Every differential input (tests/differential/test_partymigrate.py) is run original and enhanced: the enhanced build
must match the original for well-formed lists of 0..18 nominees. Then the attacks:
- a list of 19/20/25 nominees: the original writes nominees[18+] past the 0x90-byte array (into clientState and
  beyond); the enhanced drops the list, leaving nominees zeroed and never writing past nominees[17].
- truncated packets (cut in the lasthost time, missing the control byte, inside a nominee, after 8 nominees with no
  next control byte): the original loops on MSG_ReadBit's -1 or takes a partial list; the enhanced returns at once
  with the message overflowed and nothing committed to nominees.
- the runtime redirect table points the Store exe's 1401EF000 at the override.
"""
import struct

import test_partymigrate as T
from harness import OBJECTS
from store_globals import at, STORE_BUILDS

PATCH = "P0062"
BUILDS = list(STORE_BUILDS)
NAME = "PartyMigrate_ClientRead"
HANG_LIMIT = 3_000_000


def args():
    return [T.PARTY, 0, T.MSG]


def fields(writes, base, n):
    """Bytes written by the call for [base, base+n), defaulting to the setup's zero."""
    raw = bytearray(n)
    for i in range(n):
        raw[i] = writes.get(base + i, b"\0")[0]
    return bytes(raw)


def run(ctx, va, data, limit=None, **opts):
    kw = {"limit": limit} if limit else {}
    return ctx.m.call(va, args(), "void", T.setup(data, **opts), None, None, **kw)


def sm_base():
    return T.ADDR[T.STORE]["s_migrateClientData"]


def check_redirected(ctx):
    exe = ctx.m.images[0]
    table = ctx.recon.exports["t6_redirects"]
    count, = struct.unpack("<Q", bytes(ctx.m.mu.mem_read(table, 8)))
    entries = {}
    for k in range(count):
        rva, target = struct.unpack("<QQ", bytes(ctx.m.mu.mem_read(table + 8 + 32 * k, 16)))
        entries[exe.base + rva] = target
    original = ctx.original(NAME)
    assert original == at(0x1401EF000), f"{NAME} identified at {original:X}"
    assert original in entries, f"{NAME} is not in the redirect table"
    assert entries[original] == ctx.enhanced(NAME), "the redirect does not reach the enhanced handler"


def check_well_formed_matches(ctx):
    same = 0
    for inp in T.inputs():
        want = ctx.m.call(ctx.original(NAME), inp["args"], "void", inp["setup"], None, None)
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "void", inp["setup"], None, None)
        assert want[0] == got[0], f"ret differs: {want[0]!r} != {got[0]!r}"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "writes differ"
        same += 1
    assert same >= 25


def check_oversized_nominee_list_is_dropped(ctx):
    sm = sm_base()
    for count in (19, 20, 25):
        xuids = tuple(0x4141414100000000 | i for i in range(count))
        data = T.migrate_message(xuids)
        want = run(ctx, ctx.original(NAME), data)
        got = run(ctx, ctx.enhanced(NAME), data)
        assert not (isinstance(got[0], str) and got[0].startswith("fault")), f"count {count}: enhanced {got[0]}"
        # original wrote past nominees[17] (nominees[18] is clientState at +0x120)
        assert fields(want[2], sm + 0x120, 8) != bytes(8), f"count {count}: original did not overrun"
        # enhanced leaves nominees zeroed and writes nothing from clientState onward
        assert fields(got[2], sm + 0x90, 0x90) == bytes(0x90), f"count {count}: enhanced wrote nominees"
        assert fields(got[2], sm + 0x120, 0x14) == bytes(0x14), f"count {count}: wrote clientState"
        # the enhanced still records lasthostTimeMS like the original
        assert fields(got[2], sm + 0x134, 4) == struct.pack("<i", 0x12345678)


def truncated_packets():
    base = T.migrate_message((0x1111111111111111, 0x2222222222222222, 0x3333333333333333))
    eight = T.migrate_message(tuple(0x5000 + i for i in range(8)))
    return {
        "in the lasthost time": base[:2],
        "before the control byte": base[:4],
        "empty": b"",
        "control byte, no xuid": b"\x78\x56\x34\x12\x01",
        "inside the first xuid": base[:4 + 1 + 4],
        "inside the second xuid": base[:4 + 1 + 8 + 3],
        "after 8 nominees, no next control byte": eight[:4 + 1 + 64],
    }


def check_truncated_lists_are_dropped(ctx):
    sm = sm_base()
    hung = 0
    for where, data in truncated_packets().items():
        got = run(ctx, ctx.enhanced(NAME), data)
        assert not (isinstance(got[0], str) and got[0].startswith("fault")), f"cut {where}: enhanced {got[0]}"
        assert fields(got[2], T.MSG, 4) == b"\x01\x00\x00\x00", f"cut {where}: overflowed not set"
        assert fields(got[2], sm + 0x90, 0x90) == bytes(0x90), f"cut {where}: enhanced wrote nominees"
        orig = run(ctx, ctx.original(NAME), data, limit=HANG_LIMIT)
        if isinstance(orig[0], str) and "no return within" in orig[0]:
            hung += 1
        else:
            # the original may have taken the partial list and written nominees or overrun past it
            assert any(a >= sm + 0x90 for a in orig[2]), (
                f"cut {where}: original neither hung nor wrote the list: {orig[0]!r}")
    assert hung >= 3, f"only {hung} truncated packets hung the original"


CHECKS = [
    check_redirected,
    check_well_formed_matches,
    check_oversized_nominee_list_is_dropped,
    check_truncated_lists_are_dropped,
]
