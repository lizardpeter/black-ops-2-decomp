"""P0095 (B0027): the player moves in fixed 5 ms steps at any frame rate, drawn at the frame's own time (Store MP, ZM).

Whole stretches of play, frame by frame: each frame runs the enhanced CL_CreateNewCommands, CG_PredictPlayerState_Internal
and CL_SendCmd with the memory the frame before left. CL_CreateCmd's fake reads a script of the keys and the view by
time; Pmove's fake is a small player (gravity, ground friction, acceleration along the view, a jump, a weapon) whose
result depends on the size of its steps, as the real one's does. The original's functions run the same way, to show
that the script tells the frame rates apart.

Pmove itself is not run here: that real jumps, slides and dives come out the same follows from it being given the same
steps, not from a measurement.
"""
import math
import random
import struct

from unicorn import x86_const as x86

import test_cg_predict_mp as P
import test_cl_send_cmd as S

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0095"
CG, CL, NEXT, PS = P.CG, P.CLIENTS, P.NEXT, P.PS
CMDS, CMD_NUMBER, CMD_SIZE, SERVER_TIME = P.CMDS, P.CMD_NUMBER, P.CMD_SIZE, 0x2ABC
OUT_PACKETS, CONNECTION = P.OBJECTS + 0x13A000, P.OBJECTS + 0x140000
DVAR = P.OBJECTS + 0x13F000
ORIGIN, VELOCITY, VEHICLE, DATA_TIME = 0x2C24, 0x2C30, 0x2C84, 0x2CA0  # clientActive_t.cgame*
ATTACK, JUMP = 0x80000000, 0x00200000
i32, f32 = P.i32, P.f32
SHORT = 65536 / 360


def runs(kept):
    """{address: byte} as (address, bytes) runs"""
    out, start, data = [], None, bytearray()
    for a in sorted(kept):
        if start is None or a != start + len(data):
            if data:
                out.append((start, bytes(data)))
            start, data = a, bytearray()
        data += kept[a]
    return out + ([(start, bytes(data))] if data else [])


class Script:
    """keys(t) -> button word, yaw(t) -> degrees, over the server's time"""
    def __init__(self, keys=lambda t: 0, yaw=lambda t: 0.0):
        self.keys, self.yaw = keys, yaw


class Game:
    def __init__(self, ctx, script, fixed=1, original=False, start=100000, stairs=None, lan=False):
        self.ctx, self.m, self.script, self.fixed = ctx, ctx.m, script, fixed
        self.fn = ctx.original if original else ctx.enhanced
        self.kept, self.start, self.stairs, self.lan = {}, start, stairs, lan
        self.snap = (start, (0.0, 0.0, 0.0), (0.0, 0.0, 0.0), 0x3FD, 0)  # commandTime, origin, velocity, ground, weapon
        self.snapNumber, self.sequence, self.realtime = 1, 1, 5000
        self.steps, self.packets, self.shown = [], [], []
        self.last = start
        self.sent = {}
        self.hooked, self.entry = None, {}

    # ---- the player ----
    def pmove(self, mu):
        m = self.m
        pm = m._arg(mu, 0, "q")
        ps = P.rd(mu, pm, "<Q")
        t, bits = P.rd(mu, pm + 8, "<i"), P.rd(mu, pm + 12, "<I")
        yaw = P.rd(mu, pm + 8 + 0x10, "<i")
        before = P.rd(mu, ps, "<i")
        dt = (t - before) / 1000
        pos = [P.rd(mu, ps + 0x28 + 4 * i, "<f") for i in range(3)]
        vel = [P.rd(mu, ps + 0x34 + 4 * i, "<f") for i in range(3)]
        weapon = P.rd(mu, ps + 0x4C, "<i")
        ground = P.rd(mu, ps + 0xA4, "<i") != 0x3FF
        if ground and bits & JUMP:
            vel[2], ground = 250.0, False
        if ground:
            for i in range(2):
                vel[i] *= max(0.0, 1 - 5.5 * dt)
        push = 1400.0 if ground else 160.0
        a = math.radians(yaw / SHORT)
        vel[0] += math.cos(a) * push * dt
        vel[1] += math.sin(a) * push * dt
        if not ground:
            vel[2] -= 800 * dt
        pos = [p + v * dt for p, v in zip(pos, vel)]
        if pos[2] <= 0:
            pos[2], vel[2], ground = 0.0, 0.0, True
        weapon = max(0, weapon - (t - before))
        fired = weapon == 0 and bool(bits & ATTACK)
        if fired:
            weapon = 63
        if self.stairs and before < self.stairs <= t:
            m.program_write(pm + 0x24C, f32(8.0))
            m.program_write(pm + 0x248, i32(t))
        m.program_write(ps, i32(t))
        m.program_write(ps + 0x28, struct.pack("<6f", *pos, *vel))
        m.program_write(ps + 0x4C, i32(weapon))
        m.program_write(ps + 0xA4, i32(0x3FD if ground else 0x3FF))
        m.program_write(ps + 0x1F8 + 4, f32((yaw + 32768) % 65536 / SHORT - 180))
        m.program_write(ps + 0x1F8, f32(0.0))
        self.ran.append((before, t, bits, yaw, fired))
        return 0

    def create_cmd(self, mu):
        out = mu.reg_read(x86.UC_X86_REG_RCX)
        t = P.rd(mu, CL + SERVER_TIME, "<i")
        self.m.program_write(out, i32(t) + struct.pack("<II", self.script.keys(t), 0)
                             + struct.pack("<3i", 0, int(self.script.yaw(t) * SHORT) & 0xFFFF, 0) + bytes(CMD_SIZE - 24))
        return out

    def write_packet(self, mu):
        n = P.rd(mu, CL + CMD_NUMBER, "<i")
        cmds = [struct.unpack("<iI", bytes(mu.mem_read(CL + CMDS + CMD_SIZE * (i & 0x7F), 8))) for i in range(n - 31, n + 1)]
        angles = [P.rd(mu, CL + CMDS + CMD_SIZE * (i & 0x7F) + 0x10, "<i") for i in range(n - 31, n + 1)]
        before = self.sent.get(self.sequence - 1, (0, 0))[0]
        new = list(zip(range(n - 31, n + 1), cmds, angles))[32 - max(0, min(32, n - before)):]
        self.packets.append(dict(n=n, new=new, time=P.rd(mu, CL + DATA_TIME, "<i"),
                                 origin=struct.unpack("<3f", bytes(mu.mem_read(CL + ORIGIN, 12)))))
        self.sent[self.sequence] = (n, self.realtime)
        self.sequence += 1
        return 0

    def register(self, mu):
        return DVAR

    ADDRESS = {}

    def va(self, name):
        key = self.ctx.build, name
        if key not in self.ADDRESS:
            self.ADDRESS[key] = P.va(*key)
        return self.ADDRESS[key]

    # ---- a frame ----
    def setup(self, now):
        def run(w):
            P.STATE.update(m=w.m, p=dict(using=0, remote=0))
            w.write(DVAR + 0x18, i32(1))
            w.write(DVAR + 0x20, bytes([self.fixed]))
            w.u64(self.va("?cgArray@@3PAUcg_t@@A"), CG)
            w.u64(self.va("clients"), CL)
            w.write(self.va("cl_maxLocalClients"), i32(1))
            w.u64(self.va("clientConnections"), CONNECTION)
            w.write(self.va("clientUIActives") + 8, i32(10))
            w.write(self.va("cls") + 0x158, i32(self.realtime))
            w.u64(CG + 0x28, P.SNAP)
            w.u64(CG + 0x30, NEXT)
            w.u64(CL + 0x40, OUT_PACKETS)
            w.write(CL + 0x54, i32(31))
            w.write(CL + VEHICLE, i32(0x3FF))
            for k, name in enumerate(("?cg_viewZSmoothingTime@@3PEBUdvar_t@@EB", "?cg_viewZSmoothingMin@@3PEBUdvar_t@@EB",
                                      "?cg_viewZSmoothingMax@@3PEBUdvar_t@@EB")):
                at = P.DVARS + 0x100 * k
                w.u64(self.va(name), at)
                w.write(at + 0x18, i32(2))
                w.write(at + 0x20, f32((0.1, 1.0, 16.0)[k]))
            # what the frames before left, in runs: written past the harness's journal, which keeps it a byte at a time;
            # the scratch region starts each call as zeros, the rest is put back by call()
            self.restore = []
            for a, data in runs(self.kept):
                if not P.OBJECTS <= a < P.OBJECTS + 0x200000:
                    self.restore.append((a, bytes(w.m.mu.mem_read(a, len(data)))))
                w.m.mu.mem_write(a, data)
            w.write(CL + SERVER_TIME, i32(now))
            w.write(CG + 0x4808C, i32(now) + i32(self.last))
            t, pos, vel, ground, weapon = self.snap
            w.write(NEXT + 8, i32(self.snapNumber))
            w.write(NEXT + 0x10, i32(t))
            w.write(NEXT + 0x10 + 0x28, struct.pack("<6f", *pos, *vel))
            w.write(NEXT + 0x10 + 0x4C, i32(weapon))
            w.write(NEXT + 0x10 + 0xA4, i32(ground))
            w.write(CONNECTION + S.NETCHAN, i32(self.sequence))
            w.write(CONNECTION + S.NETCHAN + 0x10,
                    bytes([10 if self.lan else 8, 8, 8, 8]) + struct.pack("<HxxiiHxx", 28960, 4, 0, 0))
            for s, (n, when) in list(self.sent.items())[-32:]:
                w.write(OUT_PACKETS + 0xC * (s & 31), struct.pack("<iii", n, 0, when))
        return run

    def call(self, name, now):
        if not self.hooked:  # by address once: resolving names is most of a call's time
            fn = self.fakes()
            self.hooked = self.ctx.hooks({k: (lambda f: lambda mu: f(mu))(f) for k, f in fn.items()})
        if name not in self.entry:
            self.entry[name] = self.fn(name)
        got = self.m.call(self.entry[name], [0], "void", self.setup(now), self.hooked, {})
        for a, data in self.restore:
            self.m.mu.mem_write(a, data)
        assert not (isinstance(got[0], str) and got[0]), (name, got[0])
        self.kept.update(got[2])

    def fakes(self):
        return {"CL_CreateCmd": self.create_cmd, "Pmove": self.pmove, "CL_WritePacket": self.write_packet,
                 "_Dvar_RegisterBool": self.register, "Sys_IsLANAddress": S.is_lan,
                 "CG_InterpolatePlayerStateViewAngles": lambda mu: 0, "CG_Vehicle_UsingVehicle": lambda mu: 0,
                 "CG_InterpolatePlayerState": lambda mu: 0, "Com_Error": lambda mu: 0}

    def value(self, address, fmt):
        n = struct.calcsize(fmt)
        return struct.unpack(fmt, b"".join(self.kept.get(address + i, b"\0") for i in range(n)))

    def frame(self, now):
        self.realtime += now - self.last if now > self.last else 0
        self.call("CL_CreateNewCommands", now)
        self.ran = []
        self.call("CG_PredictPlayerState_Internal", now)
        # what CG_DrawActiveFrame and CG_PredictPlayerState leave: the frame's end, the state for the packet
        end, = self.value(PS, "<i")
        if self.fixed and self.ran and self.fn == self.ctx.enhanced:
            assert end == -(-self.ran[-1][1] // 5) * 5, (end, self.ran[-1])  # the time its whole step will have
        pos = self.value(PS + 0x28, "<3f")
        self.shown.append(dict(now=now, time=self.ran[-1][1] if self.ran else end, pos=pos, yaw=self.value(PS + 0x1FC, "<f")[0], ran=self.ran,
                               error=self.value(CG + 0x4AEC4, "<3f"), step=self.value(CG + 0x8348C, "<if")))
        for a, b in ((CG + 0x83498, i32(end)), (CG + 0x8349C, struct.pack("<3f", *pos)),
                     (CL + ORIGIN, struct.pack("<3f", *pos)), (CL + DATA_TIME, i32(now))):
            self.kept.update({a + i: b[i:i + 1] for i in range(len(b))})
        self.call("CL_SendCmd", now)
        self.last = now

    def play(self, fps, length, server=None):
        """Frames at fps for length ms; server(self, now) may bring a snapshot before a frame."""
        n = 1
        while True:
            now = self.start + int(n * 1000 / fps)
            if now > self.start + length:
                return self
            if server:
                server(self, now)
            self.frame(now)
            n += 1

    def commands(self):
        """Every command sent, once, in order: (serverTime, buttons, yaw)"""
        out = {}
        for p in self.packets:
            for n, (t, bits), yaw in p["new"]:
                assert out.setdefault(n, (t, bits, yaw)) == (t, bits, yaw), "a sent command changed"
        return [out[n] for n in sorted(out)]


def run_steps(game, commands, start):
    """The server's side: the same player moved through the commands it got."""
    dt_ok = [t for t, *_ in commands]
    return dt_ok, start


def track(game):
    """Where the player was at the end of each whole step, from every frame's replay."""
    at = {}
    for f in game.shown:
        for before, t, bits, yaw, fired in f["ran"]:
            at.setdefault(t, (before, bits, yaw, fired))
    return at


RATES = (30, 60, 144, 237, 333)
HELD = Script(keys=lambda t: JUMP if 100050 <= t < 100400 else 0)


def check_same_movement_at_any_frame_rate(ctx):
    for fps in (30, 144, 1000):
        g = Game(ctx, HELD).play(fps, 120)
        times = [t for t, *_ in g.commands() if t > g.start]
        assert times == list(range(g.start + 5, times[-1] + 1, 5)), (fps, times[:12])
        assert times[-1] > g.start + 120 - 1000 / fps - 6
        for f in g.shown:
            # drawn where the player is now, whole steps from the snapshot on and one partial step at the end
            assert f["time"] == f["now"], (fps, f["now"], f["time"])
            spans = [(b, t) for b, t, *_ in f["ran"]]
            assert all(t - b == 5 for b, t in spans[:-1]) and 0 < spans[-1][1] - spans[-1][0] <= 5, (fps, spans[-3:])
    # a jump with the same keys held: at every millisecond two rates share, and whichever way it is cut into frames, the
    # player is at the very same place
    g = {fps: Game(ctx, Script(keys=lambda t: JUMP)).play(fps, 420) for fps in RATES}
    shared = 0
    for now in range(100001, 100421):
        here = {fps: f["pos"] for fps, x in g.items() for f in x.shown if f["now"] == now}
        assert len(set(here.values())) <= 1, (now, here)
        shared += len(here) > 1
    assert shared > 60, shared
    tops = {fps: max(f["pos"][2] for f in x.shown) for fps, x in g.items()}
    assert max(tops.values()) - min(tops.values()) < 0.6, tops
    # the original, the same way: another path at every frame rate
    was = {}
    for fps in (60, 333):
        x = Game(ctx, Script(keys=lambda t: JUMP), original=True).play(fps, 420)
        was[fps] = {f["now"]: f["pos"] for f in x.shown}
    both = [abs(was[60][t][2] - was[333][t][2]) for t in was[60] if t in was[333]]
    assert max(both) > 1.0, max(both)


def check_partial_steps_are_never_sent(ctx):
    for fps in (90, 1000):
        g = Game(ctx, Script(yaw=lambda t: (t - 100000) * 0.3, keys=lambda t: JUMP)).play(fps, 90)
        at = {f["now"]: f["pos"] for f in g.shown if f["now"] % 5 == 0}
        assert g.packets
        for p in g.packets:
            assert all(t % 5 == 0 for _, (t, _), _ in p["new"])
            newest = p["new"][-1][1][0]
            assert p["time"] == newest, (p["time"], newest)  # the state reported is the newest step's ..
            if newest in at:
                assert p["origin"] == at[newest], (fps, newest, p["origin"], at[newest])
        gaps = [b["new"][-1][1][0] - a["new"][-1][1][0] for a, b in zip(g.packets, g.packets[1:])]
        assert max(gaps) <= max(5, 1000 / fps + 5), gaps  # .. and every step goes out with its frame


def check_short_presses_and_the_aim_of_a_shot(ctx):
    # at 1000 FPS a press can come and go within a step
    for down in range(100011, 100017):
        g = Game(ctx, Script(keys=lambda t: ATTACK if t == down else 0, yaw=lambda t: (t - 100000) * 0.5)).play(1000, 24)
        with_press = [(t, yaw) for t, bits, yaw in g.commands() if bits & ATTACK]
        assert len(with_press) == 1, with_press
        t, yaw = with_press[0]
        assert t == -(-down // 5) * 5, (down, t)
        assert yaw == int((down - 100000) * 0.5 * SHORT), (down, yaw)  # where the view was at the press
        # and the shot is seen in the very frame of the press
        first = next(f["now"] for f in g.shown if any(r[4] for r in f["ran"]))
        assert first == down, (down, first)
        # the view never stops following the mouse
        for f in g.shown:
            want = (f["now"] - 100000) * 0.5
            assert abs(f["yaw"] - want) < 0.02, (f["now"], f["yaw"], want)


def check_frames_faster_than_the_clock(ctx):
    # above 1000 FPS several frames have one millisecond: the view still turns on each
    turn = {"yaw": 0.0}
    g = Game(ctx, Script(yaw=lambda t: turn["yaw"]))
    for now in range(100001, 100031):
        for _ in range(3):
            turn["yaw"] += 0.4
            g.frame(now)
            assert abs(g.shown[-1]["yaw"] - turn["yaw"]) < 0.02, (now, g.shown[-1]["yaw"], turn["yaw"])
    assert [t for t, *_ in g.commands() if t > 100000] == list(range(100005, 100031, 5))


def check_snapshots_and_corrections(ctx):
    """Snapshots arrive 60 ms late with the state the server reached; a true one changes nothing, a wrong one is seen as
    an error of its size and only once."""
    for fps in (60, 250):
        for wrong in (0.0, 4.0):
            states = {}
            log = []

            def server(g, now):
                for f in g.shown[-1:]:
                    states[f["now"]] = (f["pos"], g.value(PS + 0x34, "<3f"), g.value(PS + 0xA4, "<i")[0],
                                        g.value(PS + 0x4C, "<i")[0])
                if now - g.last_snap >= 50:
                    ready = [t for t in states if t % 5 == 0 and t <= now - 60]
                    if ready:
                        t = max(ready)
                        pos, vel, ground, weapon = states[t]
                        off = wrong if not log else 0.0
                        g.snap = (t, (pos[0] + off, pos[1], pos[2]), vel, ground, weapon)
                        g.snapNumber += 1
                        g.last_snap = now
                        log.append(now)

            g = Game(ctx, Script(keys=lambda t: JUMP if t % 700 < 300 else 0))
            g.last_snap = g.start
            g.play(fps, 330, server)
            assert len(log) >= 2
            errors = [f["error"][0] for f in g.shown]
            if wrong:
                assert abs(errors[-1] + wrong) < 0.05 or min(errors) < -wrong * 0.9, (fps, errors[-5:])
                first = next(i for i, e in enumerate(errors) if e)
                assert len(set(errors[first:first + 3])) == 1, errors[first:first + 3]
            else:
                assert not any(errors), (fps, [e for e in errors if e][:3])


def check_a_stair_is_climbed_once(ctx):
    for fps in (60, 1000):
        g = Game(ctx, Script(), stairs=100052).play(fps, 90)
        steps = {f["step"] for f in g.shown if f["step"][0]}
        assert steps == {(100055, 8.0)}, (fps, steps)


def check_hitches_and_clock_changes(ctx):
    g = Game(ctx, Script())
    for now in (100010, 100018, 100600, 100607):  # a 582 ms hitch: a packet's worth of steps, the first the longest
        g.frame(now)
    assert g.shown[-2]["time"] == 100600 and g.shown[-1]["time"] == 100607
    times = [t for t, *_ in g.commands() if t > 100000]
    assert times == [100005, 100010, 100015] + list(range(100600 - 23 * 5, 100601, 5)) + [100605], times
    g.frame(100604)  # nudged back: nothing new, nothing lost
    g.frame(100612)
    assert [t for t, *_ in g.commands()][-2:] == [100605, 100610]
    # a new round: the clock starts over
    g.snap, g.snapNumber = (2000, (0.0, 0.0, 0.0), (0.0, 0.0, 0.0), 0x3FD, 0), 99
    g.last = 2000
    for now in (2003, 2011, 2016):
        g.frame(now)
    assert [t for t, *_ in g.commands()][-3:] == [2000, 2005, 2010] or [t for t, *_ in g.commands()][-3:] == [2005, 2010, 2015], \
        g.commands()[-5:]
    assert g.shown[-1]["time"] == 2016


def check_final_clock_steps(ctx):
    # Exercise the real command builder and packet selection without asking the
    # synthetic movement model to round an unrepresentable prediction boundary.
    g = Game(ctx, Script(), start=2147483640)
    for now in (2147483640, 2147483644, 2147483645, 2147483646, 2147483647, 2147483647):
        g.call("CL_CreateNewCommands", now)
        g.call("CL_SendCmd", now)
    times = [t for t, *_ in g.commands()]
    assert times == list(range(2147483640 - 23 * 5, 2147483646, 5)), times
    g.call("CL_CreateNewCommands", -2147483648)
    g.call("CL_SendCmd", -2147483648)
    assert g.commands()[-1][0] == -2147483648
    # An acknowledgement alone is due after 33 ms, across the sign transition.
    g.realtime = 2147483640
    g.call("CL_SendCmd", -2147483648)
    sent = len(g.packets)
    for delta in (32, 33):
        g.realtime = 2147483640 + delta - 2**32
        g.call("CL_SendCmd", -2147483648)
        assert len(g.packets) == sent + int(delta >= 33)


def off(mu):
    return DVAR


def check_off_is_the_original(ctx):
    def setup(p):
        base = P.setup(ctx.build, p)

        def run(w):
            base(w)
            w.write(DVAR + 0x18, i32(1))
        return run

    fakes = dict(P.FAKES, _Dvar_RegisterBool=off)
    ctx.imports({"api-ms-win-crt-convert-l1-1-0.dll!atof": (P.atof, 1)})
    for k, p in enumerate(P.params()[::4]):
        a, b = (ctx.m.call(fn("CG_PredictPlayerState_Internal"), [0], "void", setup(p), ctx.hooks(fakes), ctx.hooks(P.OBSERVE))
                for fn in (ctx.original, ctx.enhanced))
        wa, wb = ctx.canon.writes(a[2]), ctx.canon.writes(b[2])
        own = {x for x in wb if x not in wa and not P.OBJECTS <= x < P.OBJECTS + 0x200000 and not 0x140000000 <= x < 0x150000000}
        assert wa == {x: v for x, v in wb.items() if x not in own}, k
        assert [c[1:] if not isinstance(c[0], str) else c for c in a[3]] == [c[1:] if not isinstance(c[0], str) else c for c in b[3]], k


CHECKS = [check_same_movement_at_any_frame_rate, check_partial_steps_are_never_sent,
          check_short_presses_and_the_aim_of_a_shot, check_frames_faster_than_the_clock, check_snapshots_and_corrections,
          check_a_stair_is_climbed_once, check_hitches_and_clock_changes, check_final_clock_steps, check_off_is_the_original]
