"""P0080: CL_ParsePacketEntities keeps a snapshot's entities within cls.noDeltaEntities and [0, 0x3FF) (B0164).

A snapshot without a delta base (snapFlags 0x10, which the host sets) puts each entity in
cls.noDeltaEntities[cls.nextNoDeltaEntity++]; the faithful merger has no bound on the 1024 entries and lets entity
numbers leave [0, 0x3FF). The override marks the message overflowed and stops. Well-formed snapshots (every input of
tests/differential/test_cl_parse_packet_entities.py) are merged exactly as the original merges them.
"""
import struct

import test_cl_parse_packet_entities as T
from test_msg_read_delta_entity import Writer

PATCH = "P0080"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "CL_ParsePacketEntities"
ARRAY_END = T.NO_DELTA + 1024 * T.ENT  # cls offset just past noDeltaEntities


def run(ctx, va, data, no_delta=True, next_no_delta=0):
    cls = T.CLS[ctx.build]

    def setup(m):
        m.write(T.CL + 0x10, struct.pack("<QI", T.RING, T.RING_SIZE))
        m.u32(T.CL + 0x2BD8, 0)
        m.write(T.DATA, data + bytes(0x10))
        m.u32(cls + T.NEXT_NO_DELTA, next_no_delta)
    args = [T.CL, T.msg_bytes(len(data)), 4321, 0, T.frame(0x10 if no_delta else 0, 0, 0)]
    return ctx.m.call(va, args, "int", setup, ctx.hooks(T.FAKES), ctx.hooks(T.OBSERVE))


def reads(ctx, result):
    hooks = ctx.hooks({"MSG_ReadDeltaEntity": ""})
    return [c for c in result[3] if c[0] in hooks]


def overflowed(result):
    return struct.unpack("<i", result[1][0][:4])[0]


def check_valid_snapshots_unchanged(ctx):
    same = 0
    for inp in T.inputs(ctx.build):
        want = ctx.m.call(ctx.original(NAME), inp["args"], "int", inp["setup"], ctx.hooks(T.FAKES),
                          ctx.hooks(T.OBSERVE))
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "int", inp["setup"], ctx.hooks(T.FAKES),
                         ctx.hooks(T.OBSERVE))
        assert not isinstance(want[0], str) and not isinstance(got[0], str), f"faulted: {want[0]} / {got[0]}"
        assert want[0] == got[0] and want[1] == got[1], "valid snapshot: result, msg or frames differ"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "valid snapshot: writes differ"
        assert [c[1:] for c in want[3]] == [c[1:] for c in got[3]], "valid snapshot: calls differ"
        same += 1
    assert same >= 40


def check_too_many_entities_is_rejected(ctx):
    # a no-delta frame of 1100 entities (numbers repeat: the full encoding resets them), none removed: the original
    # writes entities 1024.. past cls.noDeltaEntities, the override stops at the 1025th
    w = Writer()
    w.buf = bytearray(0x1000)
    for i in range(1100):
        n = (i % 900) * 1 + 0  # below 0x3FF
        if n % 7 == 3 or n % 61 == 6:  # the fake would remove or overflow these: skip them
            n = 1
        w.bit_(0)
        w.bit_(1)
        w.bits(n, 10)
    w.bit_(0)
    w.bit_(1)
    w.bits(0x3FF, 10)
    data = w.data()
    cls = T.CLS[ctx.build]
    want = run(ctx, ctx.original(NAME), data)
    if not isinstance(want[0], str):
        # the faked reader writes nothing, so the overrun shows as the states it is handed
        assert any(c[4] >= cls + ARRAY_END for c in reads(ctx, want)), "the original stayed inside noDeltaEntities"
    got = run(ctx, ctx.enhanced(NAME), data)
    assert not isinstance(got[0], str) and overflowed(got) == 1, "not rejected"
    assert len(reads(ctx, got)) == 1024, f"enhanced read {len(reads(ctx, got))} entities"
    assert all(c[4] < cls + ARRAY_END for c in reads(ctx, got)), "enhanced handed out a state past the array"


def check_full_array_is_kept(ctx):
    # exactly 1024 entities fill the array and are all read
    w = Writer()
    w.buf = bytearray(0x1000)
    for i in range(1024):
        n = 1 if (i % 900) % 7 == 3 or (i % 900) % 61 == 6 else i % 900
        w.bit_(0)
        w.bit_(1)
        w.bits(n, 10)
    w.bit_(0)
    w.bit_(1)
    w.bits(0x3FF, 10)
    got = run(ctx, ctx.enhanced(NAME), w.data())
    assert not isinstance(got[0], str) and overflowed(got) == 0 and len(reads(ctx, got)) == 1024


def check_number_past_0x3ff_is_rejected(ctx):
    # +15 steps from 0x3FA pass over 0x3FF to 0x409: the original reads entity 0x409
    w = Writer()
    w.bit_(0)
    w.bit_(1)
    w.bits(0x3FA, 10)
    w.bit_(0)
    w.bit_(0)
    w.bits(15, 4)
    w.bit_(0)
    w.bit_(1)
    w.bits(0x3FF, 10)
    data = w.data()
    want = run(ctx, ctx.original(NAME), data, no_delta=False)
    assert any(c[-1] == 0x409 for c in reads(ctx, want)), "the original did not read entity 0x409"
    got = run(ctx, ctx.enhanced(NAME), data, no_delta=False)
    assert not isinstance(got[0], str) and overflowed(got) == 1
    assert [c[-1] for c in reads(ctx, got)] == [0x3FA], "enhanced read past 0x3FF"


CHECKS = [check_valid_snapshots_unchanged, check_too_many_entities_is_rejected, check_full_array_is_kept,
          check_number_past_0x3ff_is_rejected]
