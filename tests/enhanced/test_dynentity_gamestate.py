"""P0066 (B0147): DynEnt_ReadGameState bounds-checks the dynamic-entity id before indexing the pose/client arrays.

The Store inlines the DynEnt_Get* helpers with their asserts compiled out; an out-of-range id makes the original
index cm.dynEntPoseList/cm.dynEntClientList/cm.dynEntDefList without a bound. The enhanced build drops the rest of the
list and marks the message overflowed. In-range records match the faithful build on every differential input.
"""
import struct

import test_dynentity_gamestate as T

PATCH = "P0066"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "DynEnt_ReadGameState"


def _call(ctx, va, data, *, count0=T.COUNT0, count1=T.COUNT1, fakes=None):
    setup = T.setup(data, count0=count0, count1=count1)
    return ctx.m.call(va, [T.MSG, 0], "void", setup, fakes, None)


def _bytes_at(writes, base, n):
    return bytes(writes.get(base + i, b"\0")[0] for i in range(n))


def check_redirected(ctx):
    exe = ctx.m.images[0]
    table = ctx.recon.exports["t6_redirects"]
    count, = struct.unpack("<Q", bytes(ctx.m.mu.mem_read(table, 8)))
    entries = {}
    for k in range(count):
        rva, target = struct.unpack("<QQ", bytes(ctx.m.mu.mem_read(table + 8 + 32 * k, 16)))
        entries[exe.base + rva] = target
    original = ctx.original(NAME)
    assert original in entries, f"{NAME} is not in the redirect table"
    assert entries[original] == ctx.enhanced(NAME), "the redirect does not reach the enhanced handler"


def check_differential_inputs_match(ctx):
    fakes = ctx.hooks(T.CASES[0]["fakes"])
    same = 0
    for inp in T.CASES[0]["inputs"]:
        want = ctx.m.call(ctx.original(NAME), inp["args"], "void", inp["setup"], fakes, None)
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "void", inp["setup"], fakes, None)
        assert want[0] == got[0], f"ret differs: {want[0]!r} != {got[0]!r}"
        assert want[1] == got[1], "buffers differ"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "writes differ"
        same += 1
    assert same == len(T.CASES[0]["inputs"])


def check_out_of_range_ids_are_rejected(ctx):
    for name, data, count0, count1, pose_base, pose_index in (
        ("brush", T.record(0x130), T.COUNT0, T.COUNT1, T.POSES1, 0x130 - T.ORIGINAL - 0x100),
        ("model", T.record(0x10), 4, T.COUNT1, T.POSES0, 0x10),
    ):
        want = _call(ctx, ctx.original(NAME), data, count0=count0, count1=count1)
        got = _call(ctx, ctx.enhanced(NAME), data, count0=count0, count1=count1)
        assert not (isinstance(want[0], str) and want[0].startswith("fault")), f"{name}: original {want[0]}"
        assert not (isinstance(got[0], str) and got[0].startswith("fault")), f"{name}: enhanced {got[0]}"
        off = pose_base + pose_index * 0x20
        assert _bytes_at(want[2], off, 0x1C) != bytes(0x1C), f"{name}: original did not write the pose"
        assert _bytes_at(got[2], off, 0x1C) == bytes(0x1C), f"{name}: enhanced wrote the pose"
        assert _bytes_at(got[2], T.MSG, 4) == struct.pack("<I", 1), f"{name}: overflow not set"


CHECKS = [check_redirected, check_differential_inputs_match, check_out_of_range_ids_are_rejected]
