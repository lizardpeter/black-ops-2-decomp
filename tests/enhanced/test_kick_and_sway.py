"""P0097 (B0199): the view's kick and the gun's movement are the same at any frame rate (Store MP and ZM).

Stretches of game time, frame by frame, with all of the exe's own gun code (movement, sway, kick, bob, breathing) on a
weapon built here. A script turns the view and fires by time; every function runs with the state the frame before left.
"""
import math
import random
import struct

from unicorn.x86_const import UC_X86_REG_XMM0

import test_bg_pmove as B
import test_bg_weapons_view as V

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0097"
CG, PS, WS = V.CG, V.PS, V.WS
i32, f32, va = B.i32, B.f32, B.va
KICK = 0x6B69C
DVAR = B.OBJECTS + 0x1800
GUN = {0x808: b"\x01", 0x7CC: f32(20.0, 20.0), 0x9E4: f32(700.0, 500.0, 12.0, 25.0), 0xA38: f32(900.0, 700.0, 9.0, 30.0),}


SINF, COSF = ("api-ms-win-crt-math-l1-1-0.dll!" + n for n in ("sinf", "cosf"))


def of_xmm0(f):
    def model(m, mu):
        x = struct.unpack("<f", struct.pack("<I", mu.reg_read(UC_X86_REG_XMM0) & 0xFFFFFFFF))[0]
        mu.reg_write(UC_X86_REG_XMM0, struct.unpack("<I", f32(f(x)))[0])
    return model


sinf, cosf = of_xmm0(math.sin), of_xmm0(math.cos)


# ---- the view's kick ----

def kick(ctx, fn, frames, shots, start, variant=(1500.0, 1100.0), frac=0.0):
    """(time, pitch, yaw) after each frame; shots: {time: (pitch, yaw) speed added in the frame that reaches it}"""
    state, last, out = bytes(24), start, []
    todo = sorted(shots)
    for now in frames:
        kicked = list(struct.unpack("<6f", state))
        while todo and todo[0] <= last:
            at = todo.pop(0)
            for i in range(2):
                kicked[i] += shots[at][i]
        state = struct.pack("<6f", *kicked)

        def setup(w):
            V.weapon(w, ctx.build, 1, {}, {0x268: f32(*variant)})
            w.write(CG + 0x48088, i32(now - last))
            w.write(PS + 0x1B8, i32(1))
            w.write(PS + 0x1E0, f32(frac))
            w.write(PS + 0x204, i32(60))
            w.write(CG + KICK, state)
        got = ctx.m.call(fn, [CG], "void", setup)
        assert got[0] is None, got[0]
        state = b"".join(got[2].get(CG + KICK + i, state[i:i + 1]) for i in range(24))
        last = now
        out.append((now, *struct.unpack("<2f", state[12:20])))
    return out


def test_kick_is_the_same_at_any_frame_rate(ctx):
    enhanced, original = ctx.enhanced("CG_KickAngles"), ctx.original("CG_KickAngles")
    start = 10000
    # shots 65 ms apart, at times every frame rate below has a frame for (multiples of 100 ms / ..): see frames
    shots = {start + k * 100: (-38.0 - 3 * k, 12.0 * (-1) ** k) for k in range(5)}

    def frames(kind):
        r, out, t = random.Random(kind if isinstance(kind, int) else 0), [], start
        while t < start + 900:
            step = {"1": 1, "2": 2, "4": 4, "5": 5, "10": 10, "20": 20}.get(kind) or r.choice([1, 2, 3, 7, 16, 17])
            t = min(t + step, t - t % 100 + 100)  # a frame at every shot
            out.append(t)
        return out
    by_time = None
    for kind in ("1", "2", "4", "5", "10", "20", 3, 4):
        path = {t: (p, y) for t, p, y in kick(ctx, enhanced, frames(kind), shots, start)}
        if by_time is None:
            by_time = path
        for t, at in path.items():  # to the bit: the same milliseconds are run, whatever the frames
            assert at == by_time[t], (kind, t, at, by_time[t])
    # the original's own steps of 5 ms: the same kick, within a hundredth or two of a degree
    five = {t: (p, y) for t, p, y in kick(ctx, original, frames("5"), shots, start)}
    worst = max(abs(five[t][i] - by_time[t][i]) for t in five for i in range(2))
    assert worst < 0.04, worst
    # B0199: at 1000 FPS the original kicks less
    one = kick(ctx, original, frames("1"), shots, start)
    top = lambda path: max(-p for _, p, _ in path)
    high, low = max(-p for p, _ in five.values()), top(one)
    assert low < 0.93 * high, (low, high)
    assert abs(max(-p for p, _ in by_time.values()) - high) < 0.02 * high


def test_kick_limits(ctx):
    fn = ctx.enhanced("CG_KickAngles")
    path = kick(ctx, fn, range(1010, 1500, 10), {1000: (9000.0, -9000.0)}, 1000)
    assert 9.9 < max(p for _, p, _ in path) <= 10.0 and -10.0 <= min(y for _, _, y in path) < -9.9
    path = kick(ctx, fn, range(1010, 3000, 10), {1000: (60.0, -60.0)}, 1000)
    assert path[-1][1:] == (0.0, 0.0), path[-1]  # back at the centre, exactly


# ---- the gun ----

class Gun:
    def __init__(self, ctx, enhanced=True, fixed=1, start=100000, frac=0.0):
        self.ctx, self.m, self.fixed, self.frac = ctx, ctx.m, fixed, frac
        self.fn = (ctx.enhanced if enhanced else ctx.original)("BG_CalculateWeaponMovement")
        self.state, self.last, self.statics = bytes(0xB0), start, {}
        self.fakes = ctx.hooks({"_Dvar_RegisterBool": lambda mu: DVAR})
        ctx.imports({**B.IMPORTS, SINF: (sinf, 0), COSF: (cosf, 0)})

    def frame(self, now, view, speed=0.0, kick=(0.0, 0.0), first=False):
        """The gun's angles and origin at the frame's time; kick: speed added first."""
        s = bytearray(self.state)
        for i in range(2):
            struct.pack_into("<f", s, 0x54 + 4 * i, struct.unpack_from("<f", s, 0x54 + 4 * i)[0] + kick[i])
        if first:
            struct.pack_into("<3f", s, 0x78, *view, 0.0)

        def setup(w):
            w.write(DVAR + 0x18, i32(1))
            w.write(DVAR + 0x20, bytes([self.fixed]))
            w.u64(va(self.ctx.build, "?cgArray@@3PAUcg_t@@A"), CG)
            V.weapon(w, self.ctx.build, 1, GUN | SWAY, {})
            for a, b in self.statics.items():
                w.write(a, b)
            w.write(CG + 0x48088, i32(now - self.last) + i32(now))
            w.write(PS + 0x1B8, i32(1))
            w.write(PS + 0x94, i32(190))
            w.write(PS + 0x34, f32(speed, 0.0, 0.0))
            w.write(PS + 0x1E0, f32(self.frac))
            w.write(PS + 0x1F8, f32(*view, 0.0))
            w.write(PS + 0xBEC, i32(3))
            struct.pack_into("<Qff", s, 0, PS, speed, msec(now - self.last))
            struct.pack_into("<ii", s, 0x14, now - 3, 0)
            struct.pack_into("<i", s, 0x98, 3000)
            w.write(WS, bytes(s))
        got = self.m.call(self.fn, [WS, V.ORIGIN, V.ANGLES], "void", setup, self.fakes)
        assert got[0] is None, got[0]
        read = lambda a, n: b"".join(got[2].get(a + i, b"\0") for i in range(n))
        whole = bytearray(s)
        for i in range(0xB0):
            if WS + i in got[2]:
                whole[i:i + 1] = got[2][WS + i]
        self.state, self.last = bytes(whole), now
        self.statics.update({a: b for a, b in got[2].items() if not B.OBJECTS <= a < B.OBJECTS + 0x200000 and not 0x140000000 <= a < 0x150000000})
        return struct.unpack("<6f", read(V.ANGLES, 12) + read(V.ORIGIN, 12))


# the sway settings and the movement's rates, by the server PDB's names at the Store's offsets
SWAY = {}


def _fields():
    import sys
    from pathlib import Path
    sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "assets"))
    from layout import Layouts
    at = Layouts().x64["WeaponDef"]
    for name, value in dict(swayMaxAngle=30.0, swayLerpSpeed=6.0, swayPitchScale=0.6, swayYawScale=0.5, swayHorizScale=0.1,
                            swayVertScale=0.12, fPosMoveRate=8.0, fPosRotRate=7.0, fPosProneMoveRate=8.0,
                            fPosProneRotRate=7.0, swayShellShockScale=1.0).items():
        if name in at:
            SWAY[at[name]] = f32(value)
    return at


FIELDS = _fields()


def msec(n):
    """(float)n * 0.001f: 5 ms is a hair more than 0.005f, and the original's kick then runs a second, tiny step"""
    return struct.unpack("<f", f32(n * struct.unpack("<f", f32(0.001))[0]))[0]


def turn(t):
    """The view at a time: a smooth sweep and back."""
    s = (t - 100000) / 1000
    return (6 * math.sin(5 * s), 40 * math.sin(3 * s))


def play(ctx, frames, start=100000, shots=(), **kw):
    gun, out, todo, first = Gun(ctx, start=start, **kw), {}, list(shots), True
    for now in frames:
        k = (0.0, 0.0)
        while todo and todo[0] <= gun.last:
            todo.pop(0)
            k = (k[0] - 90.0, k[1] + 35.0)
        out[now] = gun.frame(now, turn(now), speed=150.0 if now - start > 200 else 0.0, kick=k, first=first)
        first = False
    return out


def spread(a, b, after):
    common = [t for t in a if t in b and t >= after]
    assert len(common) >= 5, len(common)
    return [max(abs(a[t][i] - b[t][i]) for t in common) for i in range(6)]


def test_gun_is_the_same_at_any_frame_rate(ctx):
    start, length = 100000, 600
    shots = (start + 100, start + 200, start + 300)
    every = lambda n: range(start + n, start + length + 1, n)
    base = play(ctx, every(5), shots=shots)
    size = [max(abs(v[i]) for v in base.values()) for i in range(6)]
    assert size[0] > 1 and size[1] > 1 and max(size[3:]) > 0.05, size  # it does move
    old = play(ctx, every(5), shots=shots, enhanced=False)
    assert max(spread(base, old, start)) < 1e-4, spread(base, old, start)  # whole steps are the original's 5 ms frames
    for n in (1, 2, 4, 10, 20):
        got = spread(base, play(ctx, every(n), shots=shots), start + 20)
        was = spread(old, play(ctx, every(n), shots=shots, enhanced=False), start + 20)
        assert max(got[:3]) < 0.12 and max(got[3:]) < 0.02, (n, got, was)
        if n < 5:  # B0199: the original's gun is somewhere else at a high frame rate
            assert max(was[:3]) > 0.2 and max(got[:3]) < 0.03, (n, got, was)
    # frames of any length, mixed
    r, t, frames = random.Random(5), start, []
    while t < start + length:
        t += r.choice([1, 2, 3, 7, 16])
        t = min(t, *(s for s in [*shots, start + length] if s > t - 16 and s not in frames), t)
        if not frames or t > frames[-1]:
            frames.append(t)
    got = spread(base, play(ctx, frames, shots=shots), start + 20)
    assert max(got[:3]) < 0.15, got


def test_other_guns_are_the_original(ctx):
    """With cl_fixedMovement 0, and for the host's players: the original, frame by frame."""
    frames = [100000 + t for t in (3, 9, 10, 26, 43, 100, 108, 125, 170)]
    a = play(ctx, frames, shots=(100010, 100100), enhanced=False)
    assert play(ctx, frames, shots=(100010, 100100), fixed=0) == a


def test_clock_set_back(ctx):
    """The server's clock nudged back a few milliseconds: the gun neither jumps nor runs the time twice."""
    gun, last = Gun(ctx), None
    start = gun.last
    for i, now in enumerate([*range(start + 4, start + 200, 4), *range(start + 190, start + 260, 4)]):
        got = gun.frame(now, turn(now), kick=(-90.0, 30.0) if i == 30 else (0.0, 0.0), first=i == 0)
        assert last is None or max(abs(x - y) for x, y in zip(got, last)) < 1.6, (now, last, got)
        last = got


CHECKS = [test_kick_is_the_same_at_any_frame_rate, test_kick_limits, test_gun_is_the_same_at_any_frame_rate,
          test_other_guns_are_the_original, test_clock_set_back]
