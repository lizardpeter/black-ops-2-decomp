"""P0111 (B0159): a player count for a group past the table is left out (Store MP and ZM)."""
import struct

import faithful_cases as F
import test_live_groups as G

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0111"
NAME = "LiveGroups_GetGroupCountsComplete"


def counts(ctx, fn, answers, count=None):
    """The table by group, and the addresses written outside it."""
    got = ctx.m.call(fn, [G.RECORD], "bool", G.setup(ctx.build, answers, count))
    assert got[0] == 1, got[0]
    a = G.ADDR[ctx.build]
    outside = [x for x in got[2] if a["results"] <= x < a["results"] + 0x100000 or x >= a["table"] + 0x1000
               and x < a["table"] + 0x100000]
    table = struct.unpack("<1024I", b"".join(got[2].get(a["table"] + i, b"\xCC") for i in range(0x1000)))
    return table, outside


def check_groups_the_rest_is_the_original(ctx):
    for i, inp in enumerate(G.inputs(ctx.build)):
        want, got = (F.outcome(ctx, ctx.m.call(fn, inp["args"], "bool", inp["setup"]))
                     for fn in (ctx.original(NAME), ctx.enhanced(NAME)))
        assert want[0] == 1 and want == got, i


def check_groups_past_the_table(ctx):
    answers = [(5, 50), (1024, 1), (0x4000, 2), (1023, 9)]
    assert counts(ctx, ctx.original(NAME), answers)[1], "the original no longer writes past its table"
    table, outside = counts(ctx, ctx.enhanced(NAME), answers)
    assert not outside, [hex(a) for a in outside[:4]]
    assert {i: n for i, n in enumerate(table) if n} == {5: 50, 1023: 9}


def check_groups_more_answers_than_room(ctx):
    table, outside = counts(ctx, ctx.enhanced(NAME), [(i % 1024, i) for i in range(1100)], 0xFFFFFFFF)
    assert not outside and table == tuple(range(1024))


CHECKS = [check_groups_the_rest_is_the_original,
          check_groups_past_the_table, check_groups_more_answers_than_room]
