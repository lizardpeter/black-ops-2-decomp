"""P0057 (B0014): the stance key's release lets go of the KB_DOWN it held while driving (Store MP and ZM).

On tests/differential/test_in_stance_store.py's inputs, and on the same inputs with KB_DOWN held by the releasing key:
- a key that doesn't hold KB_DOWN: the enhanced build is the original (result, writes, calls);
- a key that holds it: KB_DOWN is released as IN_KeyUp releases a button (the slot cleared; with no other key on it,
  inactive, its held time grown and its value 0), and everything else is what the original does given that release
  already made;
- and the case B0014 describes, the key pressed in a vehicle and released in it or after leaving it, ends with KB_DOWN
  up and the stance code free to run again.
"""
import struct

import test_in_stance_store as st

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0057"
NAME = "IN_Stance_Up"
KB_DOWN = st.KB["DOWN"] * st.KB_SIZE


def key_up(data, key, time, frame_msec):
    """IN_KeyUp on a button's bytes (src/client/cl_input.cpp)."""
    d0, d1, downtime, msec, active, pressed, val = struct.unpack("<iiIIBBxxf", data)
    if d0 == key:
        d0 = 0
    elif d1 == key:
        d1 = 0
    else:
        return data
    if d0 or d1:
        return st.kbutton(d0, d1, downtime, msec, active, pressed, val)
    msec = (msec + (time - downtime if time else frame_msec // 2)) & 0xFFFFFFFF
    return st.kbutton(d0, d1, downtime, msec, 0, pressed, 0.0)


def holds_down(p):
    d0, d1 = struct.unpack_from("<ii", p["kb"]["DOWN"])
    return p["key"] != 0 and p["key"] in (d0, d1)


def call(ctx, fn, p):
    got = ctx.m.call(fn, [0, p["key"], p["time"]], "void", st.setup(ctx.build, p), ctx.hooks(st.FAKES),
                     ctx.hooks(st.OBSERVE))
    assert not (isinstance(got[0], str) and got[0]), got[0]
    return got


def kb_down(ctx, p, got):
    kb = st.va(ctx.build, "t6s@client/cl_input.cpp@@playersKb") + KB_DOWN
    return b"".join(got[2].get(kb + i, p["kb"]["DOWN"][i:i + 1]) for i in range(st.KB_SIZE))


def calls(ctx, got):
    return [(ctx.canon.code(c[0]),) + tuple(c[1:]) if isinstance(c[0], int) else c for c in got[3]]


def inputs():
    out = []
    for p in st.params():
        out.append(p)
        held = st.kbutton(p["key"], st.rng.choice([0, 0, 9]), 1000, 3, 1, 1, 1.0)
        out.append(dict(p, kb=dict(p["kb"], DOWN=held)))
    return out


def check_matches_the_original_given_the_release(ctx):
    held = 0
    for k, p in enumerate(inputs()):
        got = call(ctx, ctx.enhanced(NAME), p)
        if not holds_down(p):
            want = call(ctx, ctx.original(NAME), p)
        else:
            held += p["connection"] >= 6
            released = key_up(p["kb"]["DOWN"], p["key"], p["time"], p["frameMsec"])
            if p["connection"] < 6:
                released = p["kb"]["DOWN"]  # not connected: nothing happens
            assert kb_down(ctx, p, got) == released, (k, kb_down(ctx, p, got).hex(), released.hex())
            want = call(ctx, ctx.original(NAME), dict(p, kb=dict(p["kb"], DOWN=released)))
        g, w = ctx.canon.writes(got[2]), ctx.canon.writes(want[2])
        kb = st.va(ctx.build, "t6s@client/cl_input.cpp@@playersKb") + KB_DOWN
        for va in range(kb, kb + st.KB_SIZE):
            g.pop(va, None)
            w.pop(va, None)
        assert g == w, (k, sorted(set(g) ^ set(w))[:6])
        assert calls(ctx, got) == calls(ctx, want), k
    assert held > 200, held


def check_driving_press_is_released(ctx):
    for eflags in (0x4000, 0):  # released in the vehicle, or after leaving it
        p = dict(st.params()[0], key=9, time=7000, connection=10, eFlags=eflags, sprinting=0, held=0, stance=0,
                 position=0, frameMsec=16)
        p["kb"] = {"STANCE": st.kbutton(9, 0, 6000, 0, 1), "DOWN": st.kbutton(9, 0, 6000, 0, 1, 1, 1.0),
                   "VEHICLEMOVEDOWN": st.kbutton(), "PRONE": st.kbutton()}
        for fn, up in ((ctx.original(NAME), False), (ctx.enhanced(NAME), True)):
            got = call(ctx, fn, p)
            d0, d1, _, msec, active = struct.unpack_from("<iiIIB", kb_down(ctx, p, got))
            assert (d0 == 0 and not active) == up, (eflags, up, d0, active)
            if up:
                assert msec == 1000, msec


CHECKS = [check_matches_the_original_given_the_release, check_driving_press_is_released]
