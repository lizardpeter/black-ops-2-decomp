"""P0064: Destructible_ReadGameState bounds the server-side destructible game-state list (B0146)."""
import struct

import test_destructible as T

PATCH = "P0064"
BUILDS = ["CoDMPServer_PC"]
NAME = "Destructible_ReadGameState"
HANG_LIMIT = 2_000_000


def fields(writes, base, n):
    raw = bytearray(n)
    for i in range(n):
        raw[i] = writes.get(base + i, b"\0")[0]
    return bytes(raw)


def call(ctx, va, data, limit=None):
    kw = {"limit": limit} if limit else {}
    return ctx.m.call(va, [T.MSG, 0], "void", T.setup(data), None, None, **kw)


def check_differential_inputs_match(ctx):
    same = 0
    for inp in T.CASES[0]["inputs"]:
        want = ctx.m.call(ctx.original(NAME), inp["args"], "void", inp["setup"], None, None)
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "void", inp["setup"], None, None)
        assert want[0] == got[0], f"ret differs: {want[0]!r} != {got[0]!r}"
        assert want[1] == got[1], "buffers differ"
        assert want[2] == got[2], "writes differ"
        same += 1
    assert same >= 10


def check_oversized_entry_list_is_dropped(ctx):
    data = T.list_bytes([(i, []) for i in range(33)])
    want = call(ctx, ctx.original(NAME), data)
    got = call(ctx, ctx.enhanced(NAME), data)
    assert not isinstance(want[0], str), "original faulted on 33 entries"
    assert not isinstance(got[0], str), f"enhanced faulted: {got[0]}"
    assert fields(want[2], T.TABLE + 32 * 0x44, 4) != bytes(4), "original did not write past the table"
    assert fields(want[2], T.COUNT, 4) == struct.pack("<I", 33), "original count not 33"
    assert fields(got[2], T.TABLE, 0x884) == bytes(0x884), "enhanced wrote entries"
    assert fields(got[2], T.COUNT, 4) == bytes(4), "enhanced changed the count"
    assert fields(got[2], T.MSG, 4) == struct.pack("<I", 1), "enhanced did not set overflowed"


def check_oversized_piece_count_is_dropped(ctx):
    for count in (33, 255):
        data = T.list_bytes([(1, list(range(count)))])
        want = call(ctx, ctx.original(NAME), data)
        got = call(ctx, ctx.enhanced(NAME), data)
        assert not isinstance(want[0], str), f"count {count}: original faulted"
        assert not isinstance(got[0], str), f"count {count}: enhanced faulted: {got[0]}"
        assert fields(want[2], T.TABLE + 0x44, 2) != bytes(2), f"count {count}: original did not overrun health"
        assert fields(got[2], T.TABLE, 0x200) == bytes(0x200), f"count {count}: enhanced wrote table"
        assert fields(got[2], T.COUNT, 4) == bytes(4), f"count {count}: enhanced changed count"
        assert fields(got[2], T.MSG, 4) == struct.pack("<I", 1), f"count {count}: overflow not set"


def _truncated():
    full = T.list_bytes([(5, [1, 2])])
    return {
        "no id": full[:0],
        "partial id": full[:1],
        "no pieces": full[:3],
        "partial first health": full[:4],
        "missing terminator": full[:6],
        "inside second health": full[:5],
    }


def check_truncated_lists_are_dropped(ctx):
    hung = 0
    for where, data in _truncated().items():
        got = call(ctx, ctx.enhanced(NAME), data)
        assert not isinstance(got[0], str), f"cut {where}: enhanced {got[0]}"
        assert fields(got[2], T.MSG, 4) == struct.pack("<I", 1), f"cut {where}: overflow not set"
        assert fields(got[2], T.COUNT, 4) == bytes(4), f"cut {where}: count changed"
        assert fields(got[2], T.TABLE, 0x100) == bytes(0x100), f"cut {where}: wrote table"
        orig = call(ctx, ctx.original(NAME), data, limit=HANG_LIMIT)
        if isinstance(orig[0], str) and ("no return within" in orig[0] or orig[0].startswith("fault")):
            hung += 1
    assert hung == len(_truncated()), f"only {hung} cut messages failed the original"


CHECKS = [
    check_differential_inputs_match,
    check_oversized_entry_list_is_dropped,
    check_oversized_piece_count_is_dropped,
    check_truncated_lists_are_dropped,
]
