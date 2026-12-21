"""P0085: Demo_ReadPacketClients keeps a film's client numbers within demo.snapshot.client[18] (B0170).

The faithful reader takes each client number from the film (five bits, up to 31, or the last number plus one with no
end) and copies the client's state into demo.snapshot.client[number] unchecked. The override treats a number outside
the 18 as a corrupt frame: the message is marked overflowed and the list ends. Well-formed films (every input of
tests/differential/test_demo_read_packet_clients.py) are read exactly as the original reads them.
"""
import struct

import test_demo_read_packet_clients as T
from test_msg_read_delta_entity import Writer

PATCH = "P0085"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "Demo_ReadPacketClients"
CFG = dict(seed=1, old=[], base=0, followed=-1, max_clients=18, playing=0, is_clip=0, inited=0, clip_state=0,
           clip_max=0x400, clip_bit=24)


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
    assert same >= 70


def numbers(*steps):
    """a client list: ("bits", n) for a five-bit number, "next" for the one-bit step"""
    w = Writer()
    w.buf = bytearray(0x400)
    w.bits(3, 5)
    for step in steps:
        w.bit_(1)
        if step == "next":
            w.bit_(1)
        else:
            w.bit_(0)
            w.bits(step[1], 5)
    w.bit_(0)
    return w.data()


def check_number_past_18_is_rejected(ctx):
    # client 17, then the one-bit step to 18, 19: the original writes client states 18 and 19, past the array
    data = numbers(("bits", 17), "next", "next")
    # past the array: demo.snapshot.prevNumClients (written anyway), then the actor states
    end = T.A[ctx.build]["demo"] + T.CLIENT + 18 * T.CS + 8
    want = ctx.m.call(ctx.original(NAME), [0, T.msg_bytes(len(data)), 1000, 0], "int",
                      lambda m: T.setup_common(m, ctx.build, data, CFG), ctx.hooks(T.FAKES), ctx.hooks(T.OBSERVE))
    assert any(end <= va < end + 2 * T.CS for va in want[2]), "the original no longer writes past client[18]?"
    got = run(ctx, ctx.enhanced(NAME), data)
    assert not any(end <= va < end + 2 * T.CS for va in got[2]), "wrote past client[18]"
    assert struct.unpack("<i", got[1][0][:4])[0] == 1, "msg not overflowed"


def check_five_bit_number_past_18_is_rejected(ctx):
    data = numbers(("bits", 31))
    end = T.A[ctx.build]["demo"] + T.CLIENT + 18 * T.CS + 8
    got = run(ctx, ctx.enhanced(NAME), data)
    assert not any(end <= va < end + 14 * T.CS for va in got[2]), "wrote past client[18]"
    assert struct.unpack("<i", got[1][0][:4])[0] == 1, "msg not overflowed"


CHECKS = [check_valid_films_unchanged, check_number_past_18_is_rejected, check_five_bit_number_past_18_is_rejected]
