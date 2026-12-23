"""P0096 (B0189, B0198): weapon delays take exactly as long as they should, at any length of the steps (Store MP, ZM).

A player holds the trigger for seconds of game time. Every step runs the game's own movement and weapon code: Pmove (the
original's or the enhanced one), the exe's PmoveSingle and all of its PM_Weapon, on a player held in place (pm_type 1) with
a weapon built here, starting from the memory the step before left. Only what looks at the world around the player is
faked. The shots are read from the ammunition.
"""
import random
import struct

import test_bg_pmove as B
from harness import TLS_BLOCK

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0096"
PS, PM = B.PS, B.PM
i32, f32 = B.i32, B.f32
ATTACK, LEFT_TRIGGER = 0x80000000, 0x80000000 >> 0x18
MARK = 0x80000000 >> (61 - 32)  # BUTTON_EXACT_WEAPON_TIME, in the second word
CAN = 0x200                     # POF_EXACT_WEAPON_TIME
# what looks at the world (a trace along the view) or at the animation script (the body's animation each step and the
# events that change it); exe addresses: none is named yet
WORLD = {"t6mp_msstore": (0x14038B680, 0x14060ABB0, 0x14060ACC0), "t6zm_msstore": (0x14038BA50, 0x14060A3A0, 0x14060A4B0)}
START = 50000
SNAP_PS = 0x20  # clSnapshot_t.ps


class Player:
    def __init__(self, ctx, enhanced=True, handler=0, fire_time=63, fire=0, perks=(), rate=0.75, burst=0, dual=0, clip=5000,
                 state=6, extra=None):
        self.ctx, self.m = ctx, ctx.m
        self.fn = (ctx.enhanced if enhanced else ctx.original)("Pmove")
        self.enhanced, self.handler = enhanced, handler
        self.kept, self.time, self.old = None, START, (0, 0)
        self.p = dict(fire_time=fire_time, fire=fire, perks=perks, rate=rate, burst=burst, dual=dual, clip=clip, extra=extra or {})
        nothing = lambda mu: 0
        self.fakes = ctx.hooks({n: nothing for n in ("BG_AdjustPositionForMover", "AdjustMovers", "RestoreMovers",
                                                     "gjkcc_prolog", "gjkcc_epilog")})
        ctx.imports(B.IMPORTS)
        self.fakes.update({a: nothing for a in WORLD[ctx.build]})
        self.timer, self.new_timer = ctx.original("PM_Weapon_WeaponTimeAdjust"), ctx.enhanced("PM_Weapon_WeaponTimeAdjust")

    def setup(self, to, buttons):
        def run(w):
            p, build = self.p, self.ctx.build
            if self.enhanced:  # as the runtime does: the exe's own calls reach the enhanced function
                w.write(self.timer, b"\x48\xB8" + struct.pack("<Q", self.new_timer) + b"\xFF\xE0")
            for k in range(4):
                B.weapon_def(w, build, k, p["fire"], p["burst"], 0,
                             {0x634: i32(p["fire_time"]), 0x81F: bytes([p["dual"]]), 0x858: i32(2), **p["extra"]})
            B.dvar(w, build, "perk_weapRateMultiplier", 0, (2, p["rate"]))
            w.write(TLS_BLOCK + 0x28, struct.pack("<Q", B.OBJECTS + 0x40000))  # bgs
            if self.kept is None:
                w.write(PS, i32(START, 1))
                w.write(PS + 0xA4, i32(0x3FF, 0x3FF, 0))
                w.write(PS + 0x14C, i32(0x3FF))  # no vehicle
                w.write(PS + 0x1B8, i32(1))
                w.write(PS + 0x238, i32(100, 0, 100, 100))
                bits = 0
                for name in p["perks"]:
                    bits |= 1 << B.BITS[name]
                w.write(PS + 0x548, struct.pack("<Q", bits))
                for i in range(15):
                    w.write(PS + 0x248 + 0x1C * i, i32(1 + i))
                    w.write(PS + 0x3EC + 4 * i, i32(9000))
                    w.write(PS + 0x428 + 4 * i, i32(p["clip"]))
            else:
                w.write(PS, self.kept)
            w.u64(PM, PS)
            w.write(PM + 8, i32(to) + struct.pack("<II", *buttons))
            w.write(PM + 0x20, i32(1))
            w.write(PM + 0x44, i32(self.time) + struct.pack("<II", *self.old) + bytes(12) + i32(1))
            w.write(PM + 0x260, bytes([self.handler]))
        return run

    def at(self, off):
        return struct.unpack_from("<i", self.kept, off)[0]

    def step(self, msec, buttons=(ATTACK, 0)):
        """Runs a step; returns the shots of the right and the left gun in it."""
        before = [self.at(0x428 + 4 * i) for i in range(2)] if self.kept else [self.p["clip"]] * 2
        size = 0x2A08
        to = self.time + msec
        out = {}

        def look(mu):
            out["ps"] = bytes(mu.mem_read(PS, size))
            return 0
        self.fakes.update(self.ctx.hooks({"RestoreMovers": look}))
        ret = self.m.call(self.fn, [PM], "void", self.setup(to, buttons), self.fakes)[0]
        assert ret is None, f"the step to {to} failed: {ret}"
        self.kept, self.time, self.old = out["ps"], to, buttons
        assert self.at(0) == to, (self.at(0), to)
        return [b - self.at(0x428 + 4 * i) for i, b in enumerate(before)]

    def shots(self, steps, buttons=(ATTACK, 0), gun=0):
        """The times of the shots over steps of the given lengths."""
        out = []
        for msec in steps:
            n = self.step(msec, buttons)[gun]
            assert n in (0, 1), n
            if n:
                out.append(self.time)
        return out


def pattern(r, choices):
    while True:
        yield r.choice(choices)


def lengths(choices, total, seed=1):
    out, r = [], random.Random(seed)
    for n in pattern(r, choices):
        if sum(out) >= total:
            return out
        out.append(n)


def even(times, delay, steps, what):
    """Each shot in the step its exact time falls in: no step's rounding adds up."""
    ends, t = [START], START
    for n in steps:
        t += n
        ends.append(t)
    for n, got in enumerate(times):
        exact = times[0] + n * delay
        due = next(e for e in ends if e >= exact - 0.5)
        assert due <= got <= due + (1 if delay != int(delay) else 0) * max(steps), (what, n, got, exact, times)


def test_shots_come_on_time(ctx):
    for delay in (63, 64, 71):
        for choices in ((5,), (1, 2, 3), (16, 17), (8,), (5, 40)) if delay == 63 else ((5,),):
            steps = lengths(choices, 900)
            times = Player(ctx, fire_time=delay).shots(steps, (ATTACK, MARK))
            assert len(times) >= 900 // delay, times
            even(times, delay, steps, (delay, choices))
    # the original's delays end with a step: 65 ms for 63 in 5 ms steps, 80 or so in a 60 FPS game's
    times = Player(ctx, enhanced=False).shots([5] * 180)
    assert {b - a for a, b in zip(times, times[1:])} == {65}, times
    times = Player(ctx, enhanced=False).shots([16] * 60)
    assert {b - a for a, b in zip(times, times[1:])} == {64}, times


def test_rate_perk_is_exact(ctx):
    delay = 63 * 0.75
    for choices in ((5,), (16, 17), (3, 8)):
        steps = lengths(choices, 1500)
        times = Player(ctx, perks=("Rate",)).shots(steps, (ATTACK, MARK))
        rate = (times[-1] - times[0]) / (len(times) - 1)
        assert abs(rate - delay) <= max(choices) / (len(times) - 1) + 0.01, (choices, rate, delay)
    # B0198: 5 / 0.75 is 6.67, 7 a step: the original's perk is worth more in 5 ms steps than it says, and the delay
    # still ends with a step
    times = Player(ctx, enhanced=False, fire_time=70, perks=("Rate",)).shots([5] * 200)
    assert {b - a for a, b in zip(times, times[1:])} == {50}, times  # 52.5 by the perk


def test_unmarked_is_the_original(ctx):
    for kw in (dict(), dict(perks=("Rate",)), dict(fire=3, burst=150), dict(fire=1), dict(dual=1)):
        for choices in ((5,), (3, 16, 60)):
            a, b = Player(ctx, enhanced=False, **kw), Player(ctx, **kw)
            r = random.Random(7)
            for msec in lengths(choices, 500):
                buttons = (r.choice([ATTACK, ATTACK, ATTACK | LEFT_TRIGGER, 0]), 0)
                assert a.step(msec, buttons) == b.step(msec, buttons), (kw, msec)
                assert a.kept == b.kept, (kw, [hex(i) for i in range(len(a.kept)) if a.kept[i] != b.kept[i]][:8])


def test_host_and_client_agree(ctx):
    for kw in (dict(), dict(perks=("Rate",)), dict(fire=3, burst=150), dict(dual=1)):
        client, host = Player(ctx, **kw), Player(ctx, handler=1, **kw)
        r = random.Random(3)
        for _ in range(100):
            # a client with this build marks its commands, one without doesn't: the host counts as the command says
            buttons = (r.choice([ATTACK, ATTACK, ATTACK | LEFT_TRIGGER, LEFT_TRIGGER, 0]), MARK if r.random() < 0.9 else 0)
            assert client.step(5, buttons) == host.step(5, buttons), kw
            assert host.at(0x18) == CAN, hex(host.at(0x18))  # the host says it can
            assert client.at(0x18) == 0
            same = client.kept[:0x18] + client.kept[0x1C:] == host.kept[:0x18] + host.kept[0x1C:]
            assert same, (kw, [hex(i) for i in range(len(host.kept)) if client.kept[i] != host.kept[i]][:8])


def test_a_tapped_trigger_is_no_faster(ctx):
    r = random.Random(11)
    for fire in (1, 0):
        p, times = Player(ctx, fire=fire), []
        for i in range(260):
            held = r.random() < 0.5
            if p.step(5, (ATTACK if held else 0, MARK))[0]:
                times.append(p.time)
        assert len(times) > 8
        for a in range(len(times)):  # over any stretch, no more shots than the delay allows
            for b in range(a + 1, len(times)):
                assert times[b] - times[a] > (b - a) * 63 - 5, (fire, times[a:b + 1])
        # a pull after a pause starts a whole delay: nothing is carried over from before it
        p = Player(ctx, fire=fire)
        assert p.step(5, (ATTACK, MARK))[0] == 1
        for _ in range(40):
            p.step(5, (0, MARK))
        first = p.shots([5] * 30, (ATTACK, MARK))
        assert first[0] == START + 5 + 200 + 5, first
        if fire == 0:
            assert first[1] - first[0] == 65, first


def test_both_guns(ctx):
    p = Player(ctx, dual=1)
    times = ([], [])
    steps = [5] * 150
    for msec in steps:
        for gun, n in enumerate(p.step(msec, (ATTACK | LEFT_TRIGGER, MARK))):
            if n:
                times[gun].append(p.time)
    for gun in range(2):
        assert len(times[gun]) >= 11, times
        even(times[gun], 63, steps, gun)


def test_client_marks_for_a_host_that_can(ctx):
    import test_fixed_movement as F
    for flags, fixed, want in ((CAN, 1, MARK), (0, 1, 0), (CAN | 0x100, 0, MARK), (0x100, 0, 0)):
        g = F.Game(ctx, F.Script(keys=lambda t: ATTACK), fixed=fixed)
        address = F.CL + 0x68 + SNAP_PS + 0x18
        g.kept.update({address + i: b for i, b in enumerate(bytes([k]) for k in i32(flags))})
        g.play(250, 40)
        n, = g.value(F.CL + F.CMD_NUMBER, "<i")
        assert n > 5
        for i in range(1, n + 1):
            words = g.value(F.CL + F.CMDS + F.CMD_SIZE * (i & 0x7F) + 4, "<II")
            assert words == (ATTACK, want), (hex(flags), fixed, i, words)


CHECKS = [test_shots_come_on_time, test_rate_perk_is_exact, test_unmarked_is_the_original, test_host_and_client_agree,
          test_a_tapped_trigger_is_no_faster, test_both_guns, test_client_marks_for_a_host_that_can]
