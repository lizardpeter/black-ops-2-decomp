"""P0086: Demo_ReadPacketActors keeps a film's actor numbers within demo.snapshot.actor[32] (B0171).

The faithful reader takes each actor number from the film (five bits, or the last number plus one with no end, or -1
past the end of the message) and copies the actor's state into demo.snapshot.actor[number] unchecked. The override
treats a number outside the 32 as a corrupt frame: the message is marked overflowed and the list ends. Well-formed
films (every input of tests/differential/test_demo_read_packet_actors.py) are read exactly as the original reads them.
"""
import struct

import test_demo_read_packet_actors as T
from test_msg_read_delta_entity import Writer

PATCH = "P0086"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "Demo_ReadPacketActors"
CFG = dict(seed=1, old=[], base=0, inited=0, clip_state=0, clip_max=0x400, clip_bit=24)


def run(ctx, va, data):
    def setup(m):
        T.setup_common(m, ctx.build, data, CFG)
    return ctx.m.call(va, [0, T.msg_bytes(len(data)), 1000, 0], "int", setup, ctx.hooks(T.FAKES),
                      ctx.hooks(T.OBSERVE))


def check_valid_films_unchanged(ctx):
    same = 0
    for inp in T.inputs(ctx.build):
        if not inp["well_formed"]:
            continue
        want = ctx.m.call(ctx.original(NAME), inp["args"], "int", inp["setup"], ctx.hooks(T.FAKES),
                          ctx.hooks(T.OBSERVE))
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "int", inp["setup"], ctx.hooks(T.FAKES),
                         ctx.hooks(T.OBSERVE))
        assert want[0] == got[0] and want[1] == got[1], "valid film: answer or msg differs"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), "valid film: writes differ"
        assert [c[1:] for c in want[3]] == [c[1:] for c in got[3]], "valid film: calls differ"
        same += 1
    assert same >= 55


def actors(*steps):
    w = Writer()
    w.buf = bytearray(0x400)
    for i in range(4):
        w.byte(5 if i == 0 else 0)
    for step in steps:
        w.bit_(1)
        if step == "next":
            w.bit_(1)
        else:
            w.bit_(0)
            w.bits(step[1], 5)
    w.bit_(0)
    return w.data()


def check_number_past_32_is_rejected(ctx):
    # actor 31, then the one-bit step to 32 and 33: the original writes actor states 32 and 33, past the array
    # (over demo.snapshot.prevNumActors and the demo state after the snapshot)
    data = actors(("bits", 31), "next", "next")
    end = T.A[ctx.build]["demo"] + T.ACTOR + 32 * T.AS
    want = ctx.m.call(ctx.original(NAME), [0, T.msg_bytes(len(data)), 1000, 0], "int",
                      lambda m: T.setup_common(m, ctx.build, data, CFG), ctx.hooks(T.FAKES), ctx.hooks(T.OBSERVE))
    assert any(end + 8 <= va < end + 2 * T.AS for va in want[2]), "the original no longer writes past actor[32]?"
    got = run(ctx, ctx.enhanced(NAME), data)
    assert not any(end + 8 <= va < end + 2 * T.AS for va in got[2]), "wrote past actor[32]"
    assert struct.unpack("<i", got[1][0][:4])[0] == 1, "msg not overflowed"


CHECKS = [check_valid_films_unchanged, check_number_past_32_is_rejected]
