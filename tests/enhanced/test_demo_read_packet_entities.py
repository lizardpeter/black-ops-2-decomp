"""P0081: Demo_ReadPacketEntities keeps a theater file's entity numbers in [0, 0x3FF) (B0150).

The faithful reader indexes demo.snapshot.ent[1024], demo.snapshot.entClientMask[1024] and cl->entityBaselines[1024]
with the entity number from the file, which +1 and +4-bit steps carry past the 0x3FF terminator. The override marks
the message overflowed and stops the frame. Well-formed files (every input of
tests/differential/test_demo_read_packet_entities.py) are read exactly as the original reads them.
"""
import struct

import test_demo_read_packet_entities as T
from test_msg_read_delta_entity import Writer

PATCH = "P0081"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "Demo_ReadPacketEntities"


def run(ctx, va, data):
    def setup(m):
        T.setup_common(m, ctx.build, data, [], 0, False, False, 1)
    return ctx.m.call(va, [0, T.msg_bytes(len(data)), 2222, -1], "int", setup, ctx.hooks(T.FAKES),
                      ctx.hooks(T.OBSERVE))


def numbers_read(ctx, result):
    hooks = ctx.hooks({"MSG_ReadDeltaEntity": ""})
    return [c[-1] for c in result[3] if c[0] in hooks]


def check_valid_files_unchanged(ctx):
    same = 0
    for inp in T.inputs(ctx.build):
        want = ctx.m.call(ctx.original(NAME), inp["args"], "int", inp["setup"], ctx.hooks(T.FAKES),
                          ctx.hooks(T.OBSERVE))
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "int", inp["setup"], ctx.hooks(T.FAKES),
                         ctx.hooks(T.OBSERVE))
        assert not isinstance(want[0], str) and not isinstance(got[0], str), f"faulted: {want[0]} / {got[0]}"
        assert want[0] == got[0] and want[1] == got[1], "valid file: result or msg differ"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "valid file: writes differ"
        assert [c[1:] for c in want[3]] == [c[1:] for c in got[3]], "valid file: calls differ"
        same += 1
    assert same >= 60


def check_number_past_0x3ff_is_rejected(ctx):
    # 0x3FA, then +15 to 0x409 (over the terminator), each with a client mask: the original writes
    # demo.snapshot.ent[0x409] and entClientMask[0x409], past both arrays
    w = Writer()
    w.bits(2, 11)
    for step in ("full", "delta"):
        if step == "full":
            w.bit_(0)
            w.bit_(1)
            w.bits(0x3FA, 10)
        else:
            w.bit_(0)
            w.bit_(0)
            w.bits(15, 4)
        w.bit_(1)
        w.bits(0x2AAAA, 18)
    w.bit_(0)
    w.bit_(1)
    w.bits(0x3FF, 10)
    data = w.data()
    demo = T.A[ctx.build]["demo"]
    mask_409 = demo + T.MASK + 0x409 * 8  # entClientMask[0x409][0]: in the client states after the array
    want = run(ctx, ctx.original(NAME), data)
    assert 0x409 in numbers_read(ctx, want), "the original did not read entity 0x409"
    assert any(mask_409 <= a < mask_409 + 4 for a in want[2]), "the original did not write entClientMask[0x409]"
    got = run(ctx, ctx.enhanced(NAME), data)
    assert not isinstance(got[0], str) and struct.unpack("<i", got[1][0][:4])[0] == 1, "not rejected"
    assert numbers_read(ctx, got) == [0x3FA], "enhanced read past 0x3FF"
    assert not any(mask_409 <= a < mask_409 + 4 for a in got[2]), "enhanced wrote entClientMask[0x409]"


def check_number_after_the_end_is_rejected(ctx):
    # the file ends inside a full 10-bit entity number: it reads as -1 and the original writes entry -1 of both arrays
    w = Writer()
    w.bits(1, 11)
    w.bit_(0)
    w.bit_(1)
    data = w.data()
    demo = T.A[ctx.build]["demo"]
    want = run(ctx, ctx.original(NAME), data)
    if not isinstance(want[0], str):
        assert any(demo + T.MASK - 8 <= a < demo + T.MASK for a in want[2]), "the original did not write mask -1"
    got = run(ctx, ctx.enhanced(NAME), data)
    assert not isinstance(got[0], str) and not numbers_read(ctx, got)
    assert not any(demo + T.MASK - 8 <= a < demo + T.MASK for a in got[2]), "enhanced wrote mask -1"


CHECKS = [check_valid_files_unchanged, check_number_past_0x3ff_is_rejected, check_number_after_the_end_is_rejected]
