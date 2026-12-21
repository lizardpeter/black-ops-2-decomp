"""P0079: MSG_ReadDeltaPlayerstate bounds every index it takes from the message (B0162).

The faithful reader toggles changed-field bits at message-chosen indices in a stack set, takes a last-changed index
up to numFields + 1 and skips that need not land on it, indexes the 15-entry ammo arrays with 4-bit values, and loops
for ever once the message runs out. The override marks the message overflowed and stops at each. Well-formed player
states (every input of tests/differential/test_msg_read_delta_playerstate.py) are read exactly as the original.
"""
import struct

import test_msg_read_delta_playerstate as T
from test_msg_read_delta_entity import Writer

PATCH = "P0079"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "MSG_ReadDeltaPlayerstate"


def run(ctx, va, schema, data):
    a = T.ADDR[ctx.build]
    ring = T.archive_bytes(1, [1000 + 10 * i for i in range(256)])
    frm = T.state(5, 1500, T.NO_VEHICLE)

    def setup(m):
        schema.write(m)
        m.write(T.DATA, data + bytes(0x10))
        m.u32(a["state"], 0)
        m.u32(a["max"], 1)
        m.write(a["clients"], struct.pack("<Q", T.CLIENTS))
        m.write(T.ARCHIVE, ring)
        m.u32(T.ARCHIVE_INDEX, 0)
        T.swaps(m, ctx.build)
    args = [0, T.msg_bytes(len(data)), 777, frm, bytes(T.PS), 1, 0xFFFFFFFF]
    return ctx.m.call(va, args, "void", setup, ctx.hooks(T.fakes(ctx.build)), ctx.hooks(T.OBSERVE)), frm


def fields_read(ctx, result):
    hooks = ctx.hooks({"MSG_ReadDeltaField": ""})
    return [(c[5] - T.FIELDS) // 0x18 for c in result[3] if c[0] in hooks]


def overflowed(result):
    return struct.unpack("<i", result[1][0][:4])[0]


def check_valid_states_unchanged(ctx):
    same = 0
    for inp in T.inputs(ctx.build):
        f = ctx.hooks(T.fakes(ctx.build))
        want = ctx.m.call(ctx.original(NAME), inp["args"], "void", inp["setup"], f, ctx.hooks(T.OBSERVE))
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "void", inp["setup"], ctx.hooks(T.fakes(ctx.build)),
                         ctx.hooks(T.OBSERVE))
        assert not isinstance(want[0], str) and not isinstance(got[0], str), f"faulted: {want[0]} / {got[0]}"
        assert want[1] == got[1], "valid state: msg, from or to differ"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "valid state: writes differ"
        assert [c[1:] for c in want[3]] == [c[1:] for c in got[3]], "valid state: calls differ"
        same += 1
    assert same >= 40


def check_toggle_past_the_set_is_rejected(ctx):
    # 8 fields with a baseline row; a changed-field distance far past them (the set holds 224 bits)
    schema = T.Schema(8, [[0x0F]], 0)
    for distance in (8, 300, 4000):
        w = Writer()
        w.bit_(0)
        w.bit_(0)
        w.bit_(1)          # by baseline row
        T.rice(w, 0, 0)
        w.bit_(1)
        T.rice(w, distance, 3)
        w.bit_(0)
        got, _ = run(ctx, ctx.enhanced(NAME), schema, w.data())
        assert not isinstance(got[0], str) and overflowed(got) == 1, f"distance {distance}: not rejected"
        assert not fields_read(ctx, got), f"distance {distance}: enhanced read fields"


def check_last_changed_past_the_fields_is_discarded(ctx):
    # 8 fields, no baseline rows: lastChanged 9 (numFields + 1) makes the original read field 8, past the list
    schema = T.Schema(8, None)
    w = Writer()
    w.bit_(0)
    w.bit_(0)
    w.bits(9, 4)
    for _ in range(9):
        w.bit_(1)          # skips of 1
    data = w.data()
    want, _ = run(ctx, ctx.original(NAME), schema, data)
    assert 8 in fields_read(ctx, want), "the original did not read the field past the list"
    got, _ = run(ctx, ctx.enhanced(NAME), schema, data)
    assert not isinstance(got[0], str) and overflowed(got) == 1 and not fields_read(ctx, got)


def check_skip_past_last_changed_is_rejected(ctx):
    schema = T.Schema(8, None)
    w = Writer()
    w.bit_(0)
    w.bit_(0)
    w.bits(3, 4)            # last changed field 2
    T.write_skip4(w, 6)     # lands on 5
    data = w.data()
    want, _ = run(ctx, ctx.original(NAME), schema, data)
    assert 5 in fields_read(ctx, want), "the original did not read field 5"
    got, _ = run(ctx, ctx.enhanced(NAME), schema, data)
    assert not isinstance(got[0], str) and overflowed(got) == 1 and not fields_read(ctx, got)


def check_ammo_index_15_is_rejected(ctx):
    # ammoNotInClip[15] is ammoInClip[0]: the original writes it, the override rejects the index
    schema = T.Schema(4, None)
    w = Writer()
    w.bit_(1)
    w.bit_(1)               # origin and vehicle sent: no archive lookups
    w.bits(0, 3)            # nothing changed
    w.bit_(0)               # stats
    w.bit_(0)               # weapons
    w.bit_(1)
    w.bits(15, 4)
    w.bits(0x155, 10)
    w.bit_(0)
    w.bit_(0)               # ammo in clip
    w.bit_(0)               # objectives
    w.bit_(0)               # hud
    data = w.data()
    want, _ = run(ctx, ctx.original(NAME), schema, data)
    assert struct.unpack("<i", want[1][2][0x428:0x42C])[0] == 0x155, "the original did not write ammoInClip[0]"
    got, frm = run(ctx, ctx.enhanced(NAME), schema, data)
    assert not isinstance(got[0], str) and overflowed(got) == 1
    assert got[1][2][0x428:0x42C] == frm[0x428:0x42C], "enhanced wrote ammoInClip[0]"


def check_truncated_toggles_are_rejected(ctx):
    # the message ends inside a changed-field distance's unary count: the original never returns
    schema = T.Schema(8, [[0x0F]], 0)
    w = Writer()
    w.bit_(0)
    w.bit_(0)
    w.bit_(1)
    T.rice(w, 0, 0)
    w.bit_(1)
    for _ in range(12):
        w.bit_(1)
    data = w.data()
    want, _ = run(ctx, ctx.original(NAME), schema, data)
    assert isinstance(want[0], str), "the original returned"
    got, _ = run(ctx, ctx.enhanced(NAME), schema, data)
    assert not isinstance(got[0], str) and overflowed(got) == 1


CHECKS = [check_valid_states_unchanged, check_toggle_past_the_set_is_rejected,
          check_last_changed_past_the_fields_is_discarded, check_skip_past_last_changed_is_rejected,
          check_ammo_index_15_is_rejected, check_truncated_toggles_are_rejected]
