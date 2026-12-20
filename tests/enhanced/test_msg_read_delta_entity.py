"""P0076: MSG_ReadDeltaEntity bounds every index it takes from the host's message (B0160).

The faithful reader toggles changed-field bits at message-chosen indices in a 128-bit stack set, copies a baseline
row at a message-chosen index, and loops for ever once the message runs out (MSG_ReadBit answers -1). The override
marks such a message overflowed and returns 0 without reading or copying any field. Well-formed entities (every
input of tests/differential/test_msg_read_delta_entity.py) are read exactly as the original reads them.
"""
import struct

import test_msg_read_delta_entity as T

PATCH = "P0076"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "MSG_ReadDeltaEntity"
FIELD_CALLS = ("MSG_ReadDeltaField", "MSG_CopyFieldOver")


def run(ctx, va, schema, data, size=None, playing=False):
    def setup(w):
        schema.write(w)
        w.write(T.DATA, data + bytes(0x10))
        w.u32(T.DEMO_STATE[ctx.build], 2 if playing else 0)
    args = [T.msg_bytes(len(data) if size is None else size), 1000, T.entity(7), bytes(0xF8), 12]
    return ctx.m.call(va, args, "int", setup, ctx.hooks(T.FAKES), ctx.hooks(T.OBSERVE))


def field_calls(ctx, result):
    return [c for c in result[3] if c[0] in ctx.hooks({n: "" for n in FIELD_CALLS})]


def assert_rejected(ctx, got, what):
    assert not isinstance(got[0], str), f"{what}: enhanced faulted or hung: {got[0]}"
    assert got[0] == 0, f"{what}: enhanced returned {got[0]}"
    overflowed = struct.unpack("<i", got[1][0][:4])[0]
    assert overflowed == 1, f"{what}: enhanced did not mark the message overflowed"
    assert not field_calls(ctx, got), f"{what}: enhanced read or copied fields"


def prefix(w, etype=None, unlinked=0):
    w.bit_(0)  # not removed
    w.bit_(1)  # has a delta
    w.bit_(unlinked)
    if etype is None:
        w.bit_(0)
    else:
        w.bit_(1)
        w.byte(etype)


def check_valid_entities_unchanged(ctx):
    same = 0
    for inp in T.inputs(ctx.build):
        want = ctx.m.call(ctx.original(NAME), inp["args"], "int", inp["setup"], ctx.hooks(T.FAKES),
                          ctx.hooks(T.OBSERVE))
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "int", inp["setup"], ctx.hooks(T.FAKES),
                         ctx.hooks(T.OBSERVE))
        assert not isinstance(want[0], str) and not isinstance(got[0], str), f"faulted: {want[0]} / {got[0]}"
        assert want[0] == got[0], "valid entity: return differs"
        assert want[1] == got[1], "valid entity: msg, from or to differ"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "valid entity: writes differ"
        assert [c[1:] for c in want[3]] == [c[1:] for c in got[3]], "valid entity: calls differ"
        same += 1
    assert same >= 70


def check_changed_field_past_the_set_is_rejected(ctx):
    # 8 fields; changed-field distances that land past the field count, past the 128-bit set, and far beyond it
    schema = T.Schema(8, [[0x0F]], 1, 0)
    for distance in (8, 40, 200, 5000):
        w = T.Writer()
        prefix(w)
        w.rice(0, 0)
        w.bit_(1)
        w.rice(distance, 3)
        w.bit_(0)
        got = run(ctx, ctx.enhanced(NAME), schema, w.data())
        assert_rejected(ctx, got, f"distance {distance}")
        want = run(ctx, ctx.original(NAME), schema, w.data())
        if not isinstance(want[0], str):  # the original toggles the out-of-range bit and reads the fields on
            assert field_calls(ctx, want), f"distance {distance}: original did not go on reading"


def check_baseline_row_past_the_table_is_rejected(ctx):
    schema = T.Schema(8, [[0x0F], [0xF0]], 1, 1)
    for index in (2, 3, 50):
        w = T.Writer()
        prefix(w)
        w.rice(index, 1)
        w.bit_(0)
        got = run(ctx, ctx.enhanced(NAME), schema, w.data())
        assert_rejected(ctx, got, f"row {index}")
        want = run(ctx, ctx.original(NAME), schema, w.data())
        assert not isinstance(want[0], str) and field_calls(ctx, want), f"row {index}: original rejected it"


def check_truncated_entity_is_rejected(ctx):
    # the message ends inside the baseline index's unary count (all one bits): the original never returns
    schema = T.Schema(8, [[0x0F]] * 4, 1, 0)
    w = T.Writer()
    prefix(w)
    for _ in range(20):
        w.bit_(1)
    data = w.data()
    got = run(ctx, ctx.enhanced(NAME), schema, data)
    assert_rejected(ctx, got, "truncated")
    want = run(ctx, ctx.original(NAME), schema, data)
    assert isinstance(want[0], str), "truncated: the original returned"


def check_etype_past_the_end_is_rejected(ctx):
    # the message ends just before the eType byte: the original asks for field list -1, then never returns
    schema = T.Schema(8, [[0x0F]], 1, 0)
    w = T.Writer()
    w.bit_(0)
    w.bit_(1)
    w.bit_(0)
    w.bit_(1)
    data = w.data()
    got = run(ctx, ctx.enhanced(NAME), schema, data)
    assert_rejected(ctx, got, "eType")
    getter = set(ctx.hooks({"MSG_GetStateFieldListForEntityType": ""}))
    assert not [c for c in got[3] if c[0] in getter], "eType: enhanced asked for a field list"
    want = run(ctx, ctx.original(NAME), schema, data)
    asked = [c for c in want[3] if c[0] in getter]
    assert asked and asked[0][1] == 0xFFFFFFFF, "eType: the original did not ask for list -1"


def check_message_ending_after_an_entity_is_kept(ctx):
    # a well-formed entity that uses every byte of the message is still read
    schema = T.Schema(40, [[0x3, 0x1]], 2, 0)
    w = T.Writer()
    prefix(w, etype=4)
    w.rice(0, 0)
    w.bit_(1)
    w.rice(39, 3)
    w.bit_(0)
    data = w.data()
    want = run(ctx, ctx.original(NAME), schema, data)
    got = run(ctx, ctx.enhanced(NAME), schema, data)
    assert not isinstance(got[0], str) and want[0] == got[0] and want[1] == got[1]
    assert [c[1:] for c in want[3]] == [c[1:] for c in got[3]]
    assert struct.unpack("<i", got[1][0][:4])[0] == 0, "full message: marked overflowed"


CHECKS = [check_valid_entities_unchanged, check_changed_field_past_the_set_is_rejected,
          check_baseline_row_past_the_table_is_rejected, check_truncated_entity_is_rejected,
          check_etype_past_the_end_is_rejected, check_message_ending_after_an_entity_is_kept]
