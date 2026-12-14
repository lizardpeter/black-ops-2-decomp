"""P0033 (B0135): the player card's name for the offline player (Store MP).

GetSelfGamertag, enhanced against the original (test_com_expressions_eval.py's inputs: the local client's controller,
its live user record's state and name, an operand stack with lists already pushed):
- a connected record (state above 0): the same writes as the original (the record's name pushed);
- a record not connected (state 0 or below) that has a name: the name pushed where the original pushes the empty
  string, and nothing else different;
- a record not connected with no name, or a local client with no controller: the empty string, as the original pushes
  for the first; for no controller the original reads the record before controller 0's, the enhanced build doesn't.
"""
import struct

import test_com_expressions_eval as ce

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0033"
TOP = ce.STACK  # the pushed operand: dataType at 0, the string at 8


def run(ctx, fn, local, mapped, controller, state, name, pushed=0):
    got = ctx.m.call(fn, [local, 0, ce.STACK], "void", ce.setup(local, mapped, controller, state, name, pushed))
    assert not isinstance(got[0], str), got[0]
    return ctx.canon.writes(got[2])


def pushed_string(writes, pushed=0):
    at = ce.STACK + pushed * 0xA8 + 8
    v = writes.get(at)
    if isinstance(v, tuple):
        return v  # ("str", text): a string literal of either image
    raw = b"".join(writes[at + i] for i in range(8))
    return struct.unpack("<Q", raw)[0]


def check_connected_unchanged(ctx):
    for local, mapped, controller in ((0, True, 0), (1, True, 2)):
        for state in (1, 2):
            for name in (b"Player", b""):
                want = run(ctx, ctx.original("GetSelfGamertag"), local, mapped, controller, state, name, 5)
                got = run(ctx, ctx.enhanced("GetSelfGamertag"), local, mapped, controller, state, name, 5)
                assert want == got, (local, controller, state, name)


def check_offline_name_shown(ctx):
    for local, mapped, controller in ((0, True, 0), (1, True, 2)):
        for state in (-1, 0):
            want = run(ctx, ctx.original("GetSelfGamertag"), local, mapped, controller, state, b"UnknownSoldier")
            got = run(ctx, ctx.enhanced("GetSelfGamertag"), local, mapped, controller, state, b"UnknownSoldier")
            assert pushed_string(want) == ("str", b""), pushed_string(want)
            assert pushed_string(got) == ce.NAME + controller * ce.RECORD_SIZE, hex(pushed_string(got))
            rest = {a: v for a, v in got.items() if not ce.STACK + 8 <= a < ce.STACK + 16}
            assert rest == {a: v for a, v in want.items() if not ce.STACK + 8 <= a < ce.STACK + 16}


def check_empty_and_no_controller(ctx):
    for state in (-1, 0):
        got = run(ctx, ctx.enhanced("GetSelfGamertag"), 0, True, 0, state, b"")
        assert pushed_string(got) == ("str", b""), pushed_string(got)
    got = run(ctx, ctx.enhanced("GetSelfGamertag"), 0, False, 0, 2, b"Player")  # no controller (-1)
    assert pushed_string(got) == ("str", b""), pushed_string(got)


CHECKS = [check_connected_unchanged, check_offline_name_shown, check_empty_and_no_controller]
