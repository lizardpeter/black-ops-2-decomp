"""P0078: MSG_ReadDeltaHudElems bounds the field indices it takes from the message (B0163).

The faithful reader takes a last changed field (6 bits) and a skip count per changed field for each HUD element in
use, checking neither against the HUD element field list, so it reads fields past the end of the array; and an
in-use count read past the end of the message (-1) clears the element before the array. The override marks the
message overflowed and stops. Well-formed messages (every input of tests/differential/test_msg_read_delta_hudelems.py)
are read exactly as the original reads them.
"""
import struct

import test_msg_read_delta_hudelems as T
from test_msg_read_delta_entity import Writer

PATCH = "P0078"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "MSG_ReadDeltaHudElems"
N = 20  # fields in the test list


TO = T.huds((1,) * T.COUNT)  # every element in use, so a clear shows


def run(ctx, va, data, size=None):
    def setup(w):
        w.write(T.DATA, data + bytes(0x10))
        w.write(T.LIST, T.list_bytes(N))
        w.u32(T.DEMO_STATE[ctx.build], 0)
    args = [T.msg_bytes(len(data) if size is None else size), 1234, bytes(T.HUDELEM * T.COUNT), TO]
    return ctx.m.call(va, args, "void", setup, ctx.hooks(T.FAKES), ctx.hooks(T.OBSERVE))


def fields_read(ctx, result):
    hooks = ctx.hooks({"MSG_ReadDeltaField": ""})
    return [(c[5] - T.FIELDS) // 0x18 for c in result[3] if c[0] in hooks]


def overflowed(result):
    return struct.unpack("<i", result[1][0][:4])[0]


def check_valid_messages_unchanged(ctx):
    same = 0
    for inp in T.inputs(ctx.build):
        want = ctx.m.call(ctx.original(NAME), inp["args"], "void", inp["setup"], ctx.hooks(T.FAKES),
                          ctx.hooks(T.OBSERVE))
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "void", inp["setup"], ctx.hooks(T.FAKES),
                         ctx.hooks(T.OBSERVE))
        assert not isinstance(want[0], str) and not isinstance(got[0], str), f"faulted: {want[0]} / {got[0]}"
        assert want[1] == got[1], "valid message: msg, from or to differ"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "valid message: writes differ"
        assert [c[1:] for c in want[3]] == [c[1:] for c in got[3]], "valid message: calls differ"
        same += 1
    assert same >= 40


def check_last_changed_past_the_list_is_rejected(ctx):
    # one element whose last changed field is 40 of a 20-field list
    w = Writer()
    w.bits(1, 5)
    w.bits(41, 6)
    for _ in range(40):
        w.bit_(1)  # skips of 1 up to field 40
    data = w.data()
    want = run(ctx, ctx.original(NAME), data)
    assert any(f >= N for f in fields_read(ctx, want)), "the original stayed inside the list"
    got = run(ctx, ctx.enhanced(NAME), data)
    assert not isinstance(got[0], str) and overflowed(got) == 1 and not fields_read(ctx, got)


def check_skip_past_last_changed_is_rejected(ctx):
    # last changed field 3, but the first skip lands on 9
    w = Writer()
    w.bits(1, 5)
    w.bits(4, 6)
    T.write_skip(w, 10)
    data = w.data()
    want = run(ctx, ctx.original(NAME), data)
    assert 9 in fields_read(ctx, want), "the original did not read the skipped-to field"
    got = run(ctx, ctx.enhanced(NAME), data)
    assert not isinstance(got[0], str) and overflowed(got) == 1 and not fields_read(ctx, got)


DEMO = {"t6mp_msstore": 0x1425A3280, "t6zm_msstore": 0x1425A1300}  # demo: an exe global, so its writes are seen


def check_count_past_the_end_is_rejected(ctx):
    # an empty message: the in-use count reads as -1, so the original's clear starts at element -1 (in the game the
    # last archival element before the current ones) and runs on through the array. The elements are put in an
    # unused stretch of the exe's demo global, where the harness reports every write.
    to = DEMO[ctx.build] + 0x2000 + T.HUDELEM
    block = T.huds((1,) * (T.COUNT + 1))  # element -1 and the 31 elements, all in use

    def call(va):
        def setup(w):
            w.write(T.LIST, T.list_bytes(N))
            w.write(to - T.HUDELEM, block)
            w.u32(T.DEMO_STATE[ctx.build], 0)
        return ctx.m.call(va, [T.msg_bytes(0), 1234, bytes(T.HUDELEM * T.COUNT), to], "void", setup,
                          ctx.hooks(T.FAKES), ctx.hooks(T.OBSERVE))

    want = call(ctx.original(NAME))
    if not isinstance(want[0], str):
        assert any(to - T.HUDELEM <= a < to for a in want[2]), "the original did not clear element -1"
    got = call(ctx.enhanced(NAME))
    assert not isinstance(got[0], str) and overflowed(got) == 1
    assert not any(to - T.HUDELEM <= a < to + T.HUDELEM * T.COUNT for a in got[2]), "enhanced changed the elements"


CHECKS = [check_valid_messages_unchanged, check_last_changed_past_the_list_is_rejected,
          check_skip_past_last_changed_is_rejected, check_count_past_the_end_is_rejected]
