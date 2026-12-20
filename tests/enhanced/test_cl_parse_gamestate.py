"""P0063: CL_ParseGamestate bounds its inlined destructible game-state list (B0145).

Every differential input (tests/differential/test_cl_parse_gamestate.py) is run original and enhanced: the enhanced
build must match the original on all 95 in-range messages. Then the attacks:
- 33 entries: the original writes entry [0][32], past the 32-entry table; the enhanced drops the list (count 0, no
  table writes) and marks the message overflowed.
- numPieces 33 or 255: the original writes health[32+] past the entry; the enhanced drops the list.
- cut messages (no id, partial id, missing piece values, missing terminator): the original loops on MSG_ReadShort's
  -1 forever (writing entries); the enhanced returns at once with the message overflowed and nothing committed.
- the runtime redirect table points the exe's 1401BA390 at the override.
"""
import struct

import test_cl_parse_gamestate as T
from store_globals import at, STORE_BUILDS

PATCH = "P0063"
BUILDS = list(STORE_BUILDS)
NAME = "CL_ParseGamestate"
HANG_LIMIT = 2_000_000

TABLE = at(0x142215670)
COUNT = at(0x1421ED620)


def fields(writes, base, n):
    raw = bytearray(n)
    for i in range(n):
        raw[i] = writes.get(base + i, b"\0")[0]
    return bytes(raw)


def _call_ctx(ctx, va, inp, limit=None):
    ctx.imports(T.IMPORTS)
    fakes = ctx.hooks(T.FAKES)
    observe = ctx.hooks(T.OBSERVE)
    kw = {"limit": limit} if limit else {}
    return ctx.m.call(va, inp["args"], "void", inp["setup"], fakes, observe, **kw)


def _canon_calls(ctx, calls, observe):
    out = []
    for c in calls:
        code = ctx.canon.code(c[0]) if isinstance(c[0], int) else c[0]
        spec = observe.get(c[0]) or observe.get(code) or ""
        args = tuple(ctx.canon.code(x) if k == "q" and isinstance(x, int) else x
                     for k, x in zip(spec, c[1:]))
        out.append((code,) + args)
    return out


def check_redirected(ctx):
    exe = ctx.m.images[0]
    table = ctx.recon.exports["t6_redirects"]
    count, = struct.unpack("<Q", bytes(ctx.m.mu.mem_read(table, 8)))
    entries = {}
    for k in range(count):
        rva, target = struct.unpack("<QQ", bytes(ctx.m.mu.mem_read(table + 8 + 32 * k, 16)))
        entries[exe.base + rva] = target
    original = ctx.original(NAME)
    assert original == at(0x1401BA390), f"{NAME} identified at {original:X}"
    assert original in entries, f"{NAME} is not in the redirect table"
    assert entries[original] == ctx.enhanced(NAME), "the redirect does not reach the enhanced handler"


def check_differential_inputs_match(ctx):
    same = 0
    ctx.imports(T.IMPORTS)
    fakes = ctx.hooks(T.FAKES)
    observe = ctx.hooks(T.OBSERVE)
    for inp in T.CASES[0]["inputs"]:
        want = ctx.m.call(ctx.original(NAME), inp["args"], "void", inp["setup"], fakes, observe)
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "void", inp["setup"], fakes, observe)
        assert want[0] == got[0], f"ret differs: {want[0]!r} != {got[0]!r}"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "writes differ"
        wc = _canon_calls(ctx, want[3], observe)
        gc = _canon_calls(ctx, got[3], observe)
        assert wc == gc, f"calls differ: {wc[:6]!r} != {gc[:6]!r}"
        same += 1
    assert same == 95, f"only {same} differential inputs ran"


def _msg_params(**kw):
    p = {
        "mapname": "mp_test", "commands": [], "constraints": [],
        "server_config_checksum": 0, "lua_checksum": 0x30A5F3,
    }
    p.update(kw)
    return p


def check_oversized_entry_list_is_dropped(ctx):
    p = _msg_params(destructibles=[(i, []) for i in range(33)])
    inp = {"args": [0, T.MSG], "setup": T.setup_for(p)}
    want = _call_ctx(ctx, ctx.original(NAME), inp)
    got = _call_ctx(ctx, ctx.enhanced(NAME), inp)
    assert not (isinstance(got[0], str) and got[0].startswith("fault")), f"enhanced {got[0]}"
    assert not (isinstance(want[0], str) and want[0].startswith("fault")), f"original {want[0]}"
    # original wrote entry [0][32] past the 32-entry table and counted it
    assert fields(want[2], TABLE + 32 * 0x44, 4) != bytes(4), "original did not write past the table"
    assert fields(want[2], COUNT, 4) == struct.pack("<I", 33), "original count not 33"
    # enhanced aborts before committing: count 0, table untouched, tail calls not reached
    assert fields(got[2], COUNT, 4) == bytes(4), "enhanced changed the destructible count"
    assert fields(got[2], TABLE, 0x884) == bytes(0x884), "enhanced wrote destructible entries"
    assert fields(got[2], T.MSG, 4) == struct.pack("<I", 1), "enhanced did not mark the message overflowed"
    assert len(got[3]) < len(want[3]), "enhanced kept parsing the tail after an oversized list"


def check_oversized_piece_count_is_dropped(ctx):
    for count in (33, 255):
        p = _msg_params(destructibles=[(1, list(range(count)))])
        inp = {"args": [0, T.MSG], "setup": T.setup_for(p)}
        want = _call_ctx(ctx, ctx.original(NAME), inp)
        got = _call_ctx(ctx, ctx.enhanced(NAME), inp)
        assert not (isinstance(got[0], str) and got[0].startswith("fault")), f"count {count}: enhanced {got[0]}"
        assert not (isinstance(want[0], str) and want[0].startswith("fault")), f"count {count}: original {want[0]}"
        # health[32] is at table + 4 + 64 = table + 0x44, entry [0][1]'s first byte
        assert fields(want[2], TABLE + 0x44, 2) != bytes(2), f"count {count}: original did not overrun health"
        assert fields(got[2], TABLE, 0x200) == bytes(0x200), f"count {count}: enhanced wrote the table"
        assert fields(got[2], COUNT, 4) == bytes(4), f"count {count}: enhanced changed the count"
        assert fields(got[2], T.MSG, 4) == struct.pack("<I", 1), f"count {count}: overflow not set"
        assert len(got[3]) < len(want[3]), f"count {count}: enhanced kept parsing the tail"


def _truncated_messages():
    p = _msg_params(destructibles=[(5, [1, 2])])
    full = T.gamestate_message(p)
    empty = T.gamestate_message(_msg_params(destructibles=[]))
    n = 0
    while n < min(len(full), len(empty)) and full[n] == empty[n]:
        n += 1
    list_len = len(T.destructible_bytes([(5, [1, 2])]))
    assert list_len == 2 + 1 + 4 + 2
    return {
        "no id": full[:n],
        "partial id": full[:n + 1],
        "no pieces": full[:n + 3],
        "partial first health": full[:n + 3 + 1],
        "missing terminator": full[:n + list_len - 1],
    }, p


def check_truncated_lists_are_dropped(ctx):
    messages, p = _truncated_messages()
    hung = 0
    for where, data in messages.items():
        def setup(w, data=data, p=p):
            T.setup_for(p)(w)
            T.write_msg(w, data)
        inp = {"args": [0, T.MSG], "setup": setup}
        got = _call_ctx(ctx, ctx.enhanced(NAME), inp)
        assert not (isinstance(got[0], str) and got[0].startswith("fault")), f"cut {where}: enhanced {got[0]}"
        assert fields(got[2], T.MSG, 4) == struct.pack("<I", 1), f"cut {where}: overflow not set"
        assert fields(got[2], COUNT, 4) == bytes(4), f"cut {where}: enhanced changed count"
        assert fields(got[2], TABLE, 0x100) == bytes(0x100), f"cut {where}: enhanced wrote the table"
        orig = _call_ctx(ctx, ctx.original(NAME), inp, limit=HANG_LIMIT)
        if isinstance(orig[0], str) and "no return within" in orig[0]:
            hung += 1
        else:
            assert isinstance(orig[0], str) and orig[0].startswith("fault") or any(
                a >= TABLE for a in orig[2]), f"cut {where}: original neither hung nor wrote: {orig[0]!r}"
    assert hung >= 3, f"only {hung} cut messages hung the original"


CHECKS = [
    check_redirected,
    check_differential_inputs_match,
    check_oversized_entry_list_is_dropped,
    check_oversized_piece_count_is_dropped,
    check_truncated_lists_are_dropped,
]
