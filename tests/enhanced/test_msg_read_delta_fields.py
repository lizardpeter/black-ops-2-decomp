"""P0077: MSG_ReadDeltaFields bounds the last-changed index and every skip (B0161).

The faithful reader accepts a last-changed index equal to the field count and never checks that the skips land on
it, so a skip past it, or a message that runs out (every skip then reads as 1), calls MSG_ReadDeltaField with fields
past the end of the array. The override marks the message overflowed and stops at either. Well-formed states (every
well-formed input of tests/differential/test_msg_read_delta_fields.py) are read exactly as the original reads them.
"""
import struct

import test_msg_read_delta_fields as T
from test_msg_read_delta_entity import Writer

PATCH = "P0077"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "MSG_ReadDeltaFields"
N = 8  # fields in the test array (T.fields_bytes writes four more after them)


def run(ctx, va, data, num_fields=N, skipped_bits=1):
    table = T.fields_bytes(num_fields, 99)

    def setup(w):
        w.write(T.DATA, data + bytes(0x10))
        w.write(T.FIELDS, table)
    args = [T.msg_bytes(len(data)), 500, bytes(0x40), bytes(0x40), num_fields, T.FIELDS, skipped_bits]
    return ctx.m.call(va, args, "void", setup, ctx.hooks(T.FAKES), ctx.hooks(T.OBSERVE))


def fields_read(ctx, result):
    hooks = ctx.hooks({"MSG_ReadDeltaField": ""})
    return [(c[5] - T.FIELDS) // 0x18 for c in result[3] if c[0] in hooks]


def overflowed(result):
    return struct.unpack("<i", result[1][0][:4])[0]


def check_valid_states_unchanged(ctx):
    same = 0
    for inp in T.inputs(ctx.build):
        if not inp["well_formed"]:
            continue
        want = ctx.m.call(ctx.original(NAME), inp["args"], "void", inp["setup"], ctx.hooks(T.FAKES),
                          ctx.hooks(T.OBSERVE))
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "void", inp["setup"], ctx.hooks(T.FAKES),
                         ctx.hooks(T.OBSERVE))
        assert not isinstance(want[0], str) and not isinstance(got[0], str), f"faulted: {want[0]} / {got[0]}"
        assert want[1] == got[1], "valid state: msg, from or to differ"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "valid state: writes differ"
        assert [c[1:] for c in want[3]] == [c[1:] for c in got[3]], "valid state: calls differ"
        same += 1
    assert same >= 50


def changed_message(last, skips, num_fields=N):
    w = Writer()
    w.bit_(1)
    w.bit_(0)
    w.bits(last, num_fields.bit_length())
    for s in skips:
        T.write_skip(w, s, 1)
    return w.data()


def check_last_changed_at_the_count_is_rejected(ctx):
    # lastChanged == numFields: the original reads field 8 of an 8-field array
    data = changed_message(N, [N + 1])
    want = run(ctx, ctx.original(NAME), data)
    assert N in fields_read(ctx, want), "the original did not read the field past the array"
    got = run(ctx, ctx.enhanced(NAME), data)
    assert not isinstance(got[0], str) and overflowed(got) == 1 and not fields_read(ctx, got)


def check_skip_past_last_changed_is_rejected(ctx):
    # lastChanged 3, but the second skip lands on 5: the original walks past the array until the message ends
    data = changed_message(3, [2, 4])
    want = run(ctx, ctx.original(NAME), data)
    if not isinstance(want[0], str):
        assert any(f >= N for f in fields_read(ctx, want)), "the original stayed inside the array"
    got = run(ctx, ctx.enhanced(NAME), data)
    assert not isinstance(got[0], str), f"enhanced faulted or hung: {got[0]}"
    assert overflowed(got) == 1, "not marked overflowed"
    assert fields_read(ctx, got) == [1], f"enhanced read {fields_read(ctx, got)}"


CHECKS = [check_valid_states_unchanged, check_last_changed_at_the_count_is_rejected,
          check_skip_past_last_changed_is_rejected]
