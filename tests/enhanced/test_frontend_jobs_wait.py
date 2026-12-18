"""P0054 (B0028): R_ToggleSmpFrameCmd runs the front end's queued batches itself instead of only polling (Store MP).

tests/differential/test_threads.py's R_ToggleSmpFrameCmd inputs (a script of busy and idle jqPoll results), with
jqAreJobsQueued and jqAssistWithBatches faked and observed: each group starts with 0, 1 or 2 queued batches, and every
assist runs one. For each input the original and the enhanced build:
- poll the 20 groups the same way, in the same order, until all are idle at once (the same jqPoll calls), and hand
  over the same frame with the same writes;
- the enhanced build, after a check that found a group busy, runs each front-end group's queued batches one at a
  time with jqAssistWithBatches(Sys_AssistSingleCallback, &1, group, null) (never a null group, which would run any
  batch in the queue), and calls Sleep(0) as the original did only in rounds where it ran none.
With every group's queue empty (the real groups' state here, as in test_onecpu.py's comparison) it is the original
call for call.
"""
import struct

import test_threads as th

BUILDS = ["t6mp_msstore"]
PATCH = "P0054"
SLEEP = (0x51EE, 0)  # test_threads.py's log entry for Sleep(0)
STATE = {}


def win32_log(writes):
    """The Win32 calls test_threads.py's import models logged (tag, argument), from the call's writes."""
    data = lambda va, n: bytes(writes.get(va + i, b"\0")[0] for i in range(n))
    count = struct.unpack("<I", data(th.LOG, 4))[0]
    return [struct.unpack("<QQ", data(th.LOG + 8 + 16 * i, 16)) for i in range(count)]


def queued(mu):
    return 1 if STATE["queued"].get(th.arg(mu, 0), 0) > 0 else 0


def assist(mu):
    group = th.arg(mu, 2)
    STATE["queued"][group] = STATE["queued"].get(group, 0) - 1
    return 0


def check_runs_front_end_batches(ctx):
    case = th.CASES[-1]
    assert case["name"] == "R_ToggleSmpFrameCmd"
    ctx.imports(th.IMPORTS)
    fakes = dict(case["fakes"], jqAreJobsQueued=queued, jqAssistWithBatches=assist)
    observe = dict(case["observe"], jqAssistWithBatches="qqqq")
    fk, ob = ctx.hooks(fakes), ctx.hooks(observe)
    poll, assist_fn = ctx.original("jqPoll"), ctx.original("jqAssistWithBatches")
    callback = ctx.original("Sys_AssistSingleCallback")
    helped_inputs = 0
    for k, inp in enumerate(case["inputs"]):
        STATE["queued"] = {}
        want = ctx.m.call(ctx.original("R_ToggleSmpFrameCmd"), inp["args"], "void", inp["setup"], fk, ob)
        want_polls = [c for c in want[3] if c[0] == poll]
        groups = [c[1] for c in want_polls[-20:]]  # the original's last check, all idle: the groups in order
        start = {g: (k + i) % 3 for i, g in enumerate(groups)}
        STATE["queued"] = dict(start)
        got = ctx.m.call(ctx.enhanced("R_ToggleSmpFrameCmd"), inp["args"], "void", inp["setup"], fk, ob)
        assert not isinstance(want[0], str) and not isinstance(got[0], str), (k, want[0], got[0])
        calls = [(ctx.canon.code(c[0]),) + tuple(c[1:]) for c in got[3]]
        assert [c for c in calls if c[0] == poll] == want_polls, f"input {k}: polls differ"
        assists = [c for c in calls if c[0] == assist_fn]
        for c in assists:
            assert ctx.canon.code(c[1]) == callback and c[3] in groups and c[4] == 0, f"input {k}: {c}"
        rounds = win32_log(want[2]).count(SLEEP)
        slept = win32_log(got[2]).count(SLEEP)
        if rounds:
            # every queued batch of every front-end group is run, once, in the first round
            assert sorted(c[3] for c in assists) == sorted(g for g in groups for _ in range(start[g])), k
            assert slept == rounds - 1, (k, rounds, slept)
            helped_inputs += 1
        else:
            assert assists == [] and slept == 0, k
        assert [e for e in win32_log(got[2]) if e != SLEEP] == [e for e in win32_log(want[2]) if e != SLEEP], k
        exe = lambda w: {a: b for a, b in ctx.canon.writes(w).items()
                         if (a < 0x180000000 or a >= 0x200000000) and not th.LOG <= a < th.LOG + 0x10000}
        assert exe(got[2]) == exe(want[2]), f"input {k}: writes differ"
    assert helped_inputs > 20, helped_inputs


CHECKS = [check_runs_front_end_batches]
