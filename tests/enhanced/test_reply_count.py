"""P0112 (B0202): a reply never has more results than were asked for (Store MP and ZM)."""
import struct

import faithful_cases as F
import test_service_lifecycle as S

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0112"
NAME = "BdRemoteTaskDeserializeReply"


def reply(ctx, fn, state):
    """What a reply left, and the count the game's callbacks see."""
    got = ctx.m.call(fn, [S.TASK, S.INPUT], "bool", S.reply_state(*state), ctx.hooks(S.REPLY_FAKES),
                     ctx.hooks(S.REPLY_OBSERVE))
    assert not isinstance(got[0], str), got[0]
    number = struct.unpack("<I", b"".join(got[2].get(S.TASK + 0x38 + i, b"\0") for i in range(4)))[0]
    return F.outcome(ctx, got), number


def too_many(state):
    return state[0] > state[1] and state[2:3] != ("none",)


def check_reply_the_rest_is_the_original(ctx):
    n = 0
    for state in S.REPLY_STATES:
        if not too_many(state):
            assert reply(ctx, ctx.original(NAME), state) == reply(ctx, ctx.enhanced(NAME), state), state
            n += 1
    assert n >= 15


def check_reply_with_too_many_results(ctx):
    for where in ("array", "list"):
        for count in (5, 9, 0xFFFFFFF0):
            want, number = reply(ctx, ctx.original(NAME), (count, 4, where))
            assert number == count, "the original no longer keeps the server's count"
            got, number = reply(ctx, ctx.enhanced(NAME), (count, 4, where))
            assert number == 4
            assert (want[0], want[3]) == (got[0], got[3])  # the same results read, the same answer


CHECKS = [check_reply_the_rest_is_the_original, check_reply_with_too_many_results]
