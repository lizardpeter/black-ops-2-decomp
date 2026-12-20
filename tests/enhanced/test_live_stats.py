"""P0067: LiveStats_SetStatChangedInternal bounds the per-field size against tmpData (B0148).

The faithful reader copies a one-byte field size into a 0x3D-byte stack buffer, checking it only against the bytes
left in the message. A field of size 0x3E..0xFF overruns the stack. The override rejects such a field as corruption
(the loop stops) before the copy. Valid messages are unchanged; an oversized field, which the original copies out of
bounds and still writes into the DDL buffer, the override drops.
"""
import test_live_stats as T

PATCH = "P0067"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "LiveStats_SetStatChangedInternal"


def buffer_bytes(writes, n=0x200):
    return bytes(b"".join(writes.get(T.BUFFER + i, b"\0") for i in range(n)))


def call(ctx, va, data, more):
    return ctx.m.call(va, [0, T.MSG, len(data), more], "void", T.setup(ctx.build, data), ctx.hooks(T.FAKES),
                      ctx.hooks(T.OBSERVE))


def check_valid_messages_unchanged(ctx):
    same = 0
    for inp in T.inputs(ctx.build):
        want = ctx.m.call(ctx.original(NAME), inp["args"], "void", inp["setup"], ctx.hooks(T.FAKES),
                          ctx.hooks(T.OBSERVE))
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "void", inp["setup"], ctx.hooks(T.FAKES),
                         ctx.hooks(T.OBSERVE))
        assert not isinstance(got[0], str), f"enhanced faulted on a valid message: {got[0]}"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "valid message: writes differ"
        assert [c[1:] for c in want[3]] == [c[1:] for c in got[3]], "valid message: calls differ"
        same += 1
    assert same >= 40


def check_oversized_field_is_dropped(ctx):
    # one field whose size exceeds sizeof(tmpData); the original copies it out of bounds and writes it into the DDL
    # buffer, the override stops at the bad size and writes nothing.
    checked = 0
    for size in (0x3E, 0x50, 0x80, 0xFF):
        data = T.message([(7, [0xA5] * size)])
        got = call(ctx, ctx.enhanced(NAME), data, 1)
        assert not isinstance(got[0], str), f"size {size:#x}: enhanced faulted: {got[0]}"
        assert buffer_bytes(got[2]) == bytes(0x200), f"size {size:#x}: enhanced wrote the oversized field"
        want = call(ctx, ctx.original(NAME), data, 1)
        if not isinstance(want[0], str):  # the original may instead fault on the stack overrun; either proves the bug
            assert buffer_bytes(want[2]) != bytes(0x200), f"size {size:#x}: original did not write the field"
        checked += 1
    assert checked == 4


def check_boundary_field_kept(ctx):
    # a field of exactly sizeof(tmpData) is still accepted (the bound is > , not >=).
    data = T.message([(9, list(range(0x3D)))])
    want = call(ctx, ctx.original(NAME), data, 1)
    got = call(ctx, ctx.enhanced(NAME), data, 1)
    assert not isinstance(got[0], str) and not isinstance(want[0], str)
    assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "0x3D field: override changed a valid field"
    assert buffer_bytes(got[2]) != bytes(0x200), "0x3D field: not written"


CHECKS = [check_valid_messages_unchanged, check_oversized_field_is_dropped, check_boundary_field_kept]
