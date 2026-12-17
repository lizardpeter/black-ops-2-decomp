"""P0041 (B0111, B0112, B0113): the window procedure's unchecked dvars, session-lock pause and cursor index (Store MP
and ZM).

MainWndProc in the enhanced build against the original, with tests/differential/test_win_wndproc.py's models:
- WM_MOVE in a window with vid_xpos or vid_ypos unregistered: no fault (the original's clears `modified` through
  null), the position set as before;
- the session lock pauses only a game that isn't paused, and the unlock ends only that pause: lock then unlock from
  0 sets 1 then 0 as the original does; a pause that was already on (cl_paused 1 or 2) is left alone and not ended by
  the unlock; an unpause in between (cl_paused 0 at the unlock) stays 0, where the original goes to -1; an unlock
  with no lock before it changes nothing;
- WM_SETCURSOR with the UI's cursor type outside the five cursors: no cache or resource read past their ends, left
  to Windows' default as when no game cursor is shown; types 0 to 4 as the original.
"""
import struct

import test_win_wndproc as wp
from test_mouse import _map

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0041"
LOCK, UNLOCK = 7, 8


def base(msg):
    return next((a, p) for a, p in wp.PARAMS if a[1] == wp.WM[msg])


def run(ctx, fn, args, p, setup_more=None):
    ctx.imports(wp.IMPORTS)
    setup = wp.setup(p)

    def both(w):
        setup(w)
        if setup_more:
            setup_more(w)
    got = ctx.m.call(fn, args, "int64", both, ctx.hooks(wp.FAKES), ctx.hooks(wp.SEEN))
    return got


def flag_va(ctx):
    return _map(ctx)["?s_sessionLockPaused@@3_NA"]


def pause_sets(ctx, got):
    slot = wp.DVARS + list(wp.DVAR_SLOTS).index("cl_paused") * 0x80
    sets = ctx.hooks({"Dvar_SetIntFromSource": ""})
    return [c[2] - (1 << 32) if c[2] & 0x80000000 else c[2] for c in got[3]
            if isinstance(c[0], int) and c[0] in sets and c[1] == slot]


def session(ctx, fn, change, paused, flag=None):
    args, p = base("WTSSESSION_CHANGE")
    p = dict(p, dvars=dict(p["dvars"], cl_paused=paused), types=dict(p["types"], cl_paused=6))
    more = (lambda w: w.write(flag_va(ctx), bytes([flag]))) if flag is not None else None
    got = run(ctx, fn, [args[0], args[1], change, args[3]], p, more)
    assert not isinstance(got[0], str), got[0]
    flag_after = got[2].get(flag_va(ctx), None) if flag is not None else None
    return pause_sets(ctx, got), flag_after


def check_session_lock_owns_its_pause(ctx):
    enhanced, original = ctx.enhanced("MainWndProc"), ctx.original("MainWndProc")
    # lock from unpaused: paused, and the pause is the lock's
    sets, flag = session(ctx, enhanced, LOCK, 0, flag=0)
    assert sets == [1] and flag == b"\1", (sets, flag)
    # its unlock ends it
    sets, flag = session(ctx, enhanced, UNLOCK, 1, flag=1)
    assert sets == [0] and flag == b"\0", (sets, flag)
    # paused already (a menu, or Zombies' 2): left alone, and not the lock's
    for paused in (1, 2):
        sets, flag = session(ctx, enhanced, LOCK, paused, flag=0)
        assert sets == [] and flag in (None, b"\0"), (paused, sets, flag)
    # unpaused in between: the unlock leaves 0, where the original sets -1
    sets, flag = session(ctx, enhanced, UNLOCK, 0, flag=1)
    assert sets == [] and flag == b"\0", (sets, flag)
    want, _ = session(ctx, original, UNLOCK, 0)
    assert want[-1] == -1, want  # the fault being fixed
    # an unlock with no lock of its own: nothing changed (the original ends someone else's pause)
    sets, _ = session(ctx, enhanced, UNLOCK, 1, flag=0)
    assert sets == [], sets


def check_move_without_position_dvars(ctx):
    args, p = base("MOVE")
    p = dict(p, dvars=dict(p["dvars"], r_fullscreen=0), types=dict(p["types"], r_fullscreen=6))  # in a window
    for missing in ("vid_xpos", "vid_ypos"):
        q = dict(p, dvars=dict(p["dvars"], **{missing: None}))
        assert isinstance(run(ctx, ctx.original("MainWndProc"), args, q)[0], str), "the original didn't fault"
        got = run(ctx, ctx.enhanced("MainWndProc"), args, q)
        assert not isinstance(got[0], str), (missing, got[0])
    want = run(ctx, ctx.original("MainWndProc"), args, p)
    got = run(ctx, ctx.enhanced("MainWndProc"), args, p)
    assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2])


def check_cursor_type_out_of_range(ctx):
    args, p = base("SETCURSOR")
    args = [args[0], args[1], args[2], 1]  # HTCLIENT
    shown = dict(p, show=0, show_game=1, cache=[0] * 5, cache_800=[0] * 5)
    hidden = dict(shown, show_game=0)
    plain = run(ctx, ctx.enhanced("MainWndProc"), args, dict(hidden, cursor_type=0))
    for cursor_type in (5, 6, -1, 0x7FFFFFFF):
        got = run(ctx, ctx.enhanced("MainWndProc"), args, dict(shown, cursor_type=cursor_type))
        assert not isinstance(got[0], str), (cursor_type, got[0])
        assert got[0] == plain[0], (cursor_type, got[0], plain[0])
        assert ctx.canon.writes(got[2]) == ctx.canon.writes(plain[2]), cursor_type
    for cursor_type in range(5):
        want = run(ctx, ctx.original("MainWndProc"), args, dict(shown, cursor_type=cursor_type))
        got = run(ctx, ctx.enhanced("MainWndProc"), args, dict(shown, cursor_type=cursor_type))
        assert got[0] == want[0] and ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), cursor_type


CHECKS = [check_session_lock_owns_its_pause, check_move_without_position_dvars, check_cursor_type_out_of_range]
