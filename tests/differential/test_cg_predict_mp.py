"""cgame_mp/cg_predict_mp.cpp (Store MP and ZM): CG_PredictPlayerState_Internal.

The exe's own CL_GetUserCmd reads the command ring; everything else it calls is faked and observed with its arguments.
Pmove's fake moves the predicted state: commandTime becomes the command's time and the origin, delta_angles, viewChange
and viewChangeTime follow from it and the command's angles, so the order and number of the steps and which commands
they were given all show in the result. The inputs cover the free camera with and without a highlight reel, a followed
player and a film, cg_nopredict, the ring's edges (too few commands, no newer one, times that repeat or run backwards),
staying in the air between snapshots, prediction errors of each size and age, vehicle seats that turn, items to touch,
the stance reset, the cursor hint and the step smoothing on each side of its limits, with dvars of each type.
"""
import random
import struct

from unicorn.x86_const import UC_X86_REG_XMM0

import symbols
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
CG = OBJECTS                      # cg_t, 0x834B8 bytes used
CLIENTS = OBJECTS + 0x90000       # clientActive_t, 0x44AC8 bytes used
SNAP, NEXT = OBJECTS + 0x120000, OBJECTS + 0x124000   # snapshot_s heads
DVARS = OBJECTS + 0x130000
PLAYBACK = OBJECTS - 0xC0000                         # demoPlayback: its cameraMode is at OBJECTS + 0x14C00 (inside cg_t's
                                                      # snapshots, unused here), its reel flag at OBJECTS + 0x1AA998
ITEMS = OBJECTS + 0x138000
PS = CG + 0x480A8
CMDS, CMD_NUMBER, CMD_SIZE = 0x42CC4, 0x44AC4, 0x3C
STATE = {}


def va(build, name):
    hit = symbols.resolve(build, name)
    assert hit, f"{name} not identified in {build}"
    return hit[0]


def f32(x):
    return struct.pack("<f", x)


def i32(x):
    return struct.pack("<i", (x + 0x80000000) % 0x100000000 - 0x80000000)


def rd(mu, a, fmt):
    return struct.unpack(fmt, bytes(mu.mem_read(a, struct.calcsize(fmt))))[0]


def pmove(mu):
    m, p = STATE["m"], STATE["p"]
    pm = m._arg(mu, 0, "q")
    ps = rd(mu, pm, "<Q")
    t, yaw, old = rd(mu, pm + 8, "<i"), rd(mu, pm + 8 + 0x10, "<i"), rd(mu, pm + 0x44, "<i")
    m.observed.append(("pmove", t, yaw, old, rd(mu, pm + 0x80, "<i"), mu.mem_read(pm + 0x260, 1)[0], rd(mu, pm + 0x264, "<i")))
    dt = t - rd(mu, ps, "<i")
    m.program_write(ps, i32(t))
    for k, speed in enumerate((0.19, -0.07, 0.013)):
        m.program_write(ps + 0x28 + 4 * k, f32(rd(mu, ps + 0x28 + 4 * k, "<f") + speed * dt + yaw * 1e-6))
    if p["turn"]:
        for k in range(3):
            m.program_write(ps + 0x98 + 4 * k, f32(rd(mu, ps + 0x98 + 4 * k, "<f") + p["turn"] * (k + 1)))
    if p["step"]:
        m.program_write(pm + 0x24C, f32(p["step"]))
        m.program_write(pm + 0x248, i32(t if p["stepNow"] else p["stepStart"]))
    return 0


def interpolate(mu):
    """CG_InterpolatePlayerState: moves the predicted view and origin."""
    m = STATE["m"]
    m.program_write(PS + 0x28, struct.pack("<3f", 5.5, -6.25, 7.75))
    m.program_write(PS + 0x1F8, struct.pack("<3f", 1.5, 2.5, 3.5))
    return 0


def seat(mu):
    m = STATE["m"]
    m.program_write(m._arg(mu, 2, "q"), struct.pack("<3f", 100.0, 200.0, 300.0))
    m.observed.append(("seat", m._arg(mu, 0, "i"), m._arg(mu, 1, "i")))
    return 0


def mover(mu):
    m = STATE["m"]
    sp_args = [m._arg(mu, i, "i") for i in range(5)]
    origin, angles = m._arg(mu, 5, "q"), m._arg(mu, 6, "q")
    m.observed.append(("mover", sp_args[0] & 0xFF, *sp_args[1:], origin, bytes(mu.mem_read(angles, 12))))
    m.program_write(origin, struct.pack("<3f", 9.0, 8.0, 7.0))
    return 0


def dvar(w, build, name, k, value):
    """value None: not registered yet; (type, value) otherwise."""
    at = DVARS + 0x100 * k
    w.u64(va(build, name), at if value is not None else 0)
    if value is None:
        return
    kind, v = value
    w.write(at + 0x18, i32(kind))
    if kind == 1:
        w.write(at + 0x20, bytes([v]))
    elif kind == 2:
        w.write(at + 0x20, f32(v))
    elif kind == 6:
        w.write(at + 0x20, i32(v))
    else:
        w.write(at + 0x80, str(v).encode() + b"\0")
        w.u64(at + 0x20, at + 0x80)


def setup(build, p):
    def run(w):
        STATE.update(m=w.m, p=p)
        w.u64(va(build, "?cgArray@@3PAUcg_t@@A"), CG)
        w.u64(va(build, "clients"), CLIENTS)
        w.write(va(build, "cl_maxLocalClients"), i32(1))
        w.u64(CG + 0x28, SNAP)
        w.u64(CG + 0x30, NEXT)
        w.write(CG + 8, i32(p["demoType"]))
        w.write(CG + 0x48084, f32(p["lerp"]))
        w.write(CG + 0x4808C, struct.pack("<ii", p["time"], p["time"] - 3))
        demo = va(build, "?demo@@3UdemoMain@@A")
        w.write(demo + 0x88, i32(2 if p["camera"] is not None else 0))
        if p["camera"] is not None:
            w.write(demo + 0x8C, i32(p["reelMode"]))
            w.write(demo + 0xB0688, bytes([p["inited"]]))
            w.u64(demo + 0xB0680, PLAYBACK)
            w.write(PLAYBACK + 0xD4C00, i32(p["camera"]))
            w.write(PLAYBACK + 0x26A998, bytes([p["reel"]]))
        # the two snapshots' player states, and the state predicted last frame
        r = random.Random(p["seed"])
        for at, t in ((SNAP + 0x10, p["snapTime"] - 50), (NEXT + 0x10, p["snapTime"])):
            w.write(at, i32(t) + i32(p["pmType"]))
            w.write(at + 0x18, i32(p["otherFlags"]))
            w.write(at + 0x28, struct.pack("<3f", *(r.uniform(-900, 900) for _ in range(3))))
            w.write(at + 0x90, f32(p["lean"]))
            w.write(at + 0x98, struct.pack("<3f", *(r.uniform(-180, 180) for _ in range(3))))
            w.write(at + 0xA4, i32(p["ground"]) + i32(17))
            w.write(at + 0xFC, i32(p["eFlags"]))
            w.write(at + 0x1A0, i32(4))
            w.write(at + 0x1F8, struct.pack("<3f", *(r.uniform(-180, 180) for _ in range(3))))
            w.write(at + 0x478, i32(p["seat"]))
            w.write(at + 0x484, i32(p["link"]))
            w.write(at + 0x494, i32(p["hint"]) + i32(55) + i32(66))
            w.write(at + 0xC, i32(p["pmFlags"]))
        w.write(NEXT + 8, i32(p["serverTime"]))
        w.write(PS, i32(p["snapTime"] + p["kept"]) + i32(p["pmType"]))
        w.write(PS + 0x28, struct.pack("<3f", 11.0, 22.0, 33.0))
        w.write(PS + 0xA4, i32(p["ground"]) + i32(17))
        w.write(CG + 0x4AAB0, i32(p["override"]))
        # the last frame's end: at a command's time, off by p["miss"] from where that command leads now
        w.write(CG + 0x83484, bytes([p["teleported"]]))
        w.write(CG + 0x8348C, i32(p["stepStart"]) + f32(p["stepChange"]))
        w.write(CG + 0x83498, i32(p["oldTime"]))
        w.write(CG + 0x8349C, struct.pack("<6f", *p["old"], 12.0, -34.0, 0.5))
        w.write(CG + 0x4AEC0, i32(p["errorTime"]) + struct.pack("<3f", 3.0, -2.0, 1.0))
        # the commands
        n = p["cmdNumber"]
        w.write(CLIENTS + CMD_NUMBER, i32(n))
        w.write(CLIENTS + 0x2BE8, i32(2))
        w.write(CLIENTS + 0x2CA4, struct.pack("<3f", 10.0, 20.0, 30.0))
        for back, (t, angle) in enumerate(p["cmds"]):
            at = CLIENTS + CMDS + CMD_SIZE * ((n - back) & 0x7F)
            w.write(at, i32(t) + bytes(8) + struct.pack("<3i", angle, angle ^ 0x155, angle // 3) + bytes([back]) * 4)
        keys = va(build, "t6s@client/cl_input.cpp@@playersKb")
        w.write(keys + 0x2B0, bytes([p["prone"]]))
        w.write(keys + 0x118, bytes([p["down"]]))
        w.write(va(build, "?cg_itemEntityCount@@3HA"), i32(p["items"]))
        for i in range(p["items"]):
            w.u64(va(build, "?cg_itemEntities@@3PAPEAUcentity_t@@A") + 8 * i, ITEMS + 0x40 * i)
        for k, name in enumerate(("?cg_nopredict@@3PEBUdvar_t@@EB", "?cg_viewZSmoothingTime@@3PEBUdvar_t@@EB",
                                  "?cg_viewZSmoothingMin@@3PEBUdvar_t@@EB", "?cg_viewZSmoothingMax@@3PEBUdvar_t@@EB")):
            dvar(w, build, name, k, p["dvars"][k])
    return run


BASE = dict(demoType=0, lerp=0.5, time=50000, camera=None, reelMode=0, reel=0, inited=1, seed=1, snapTime=49900, pmType=0,
            otherFlags=0, lean=0.0, ground=5, eFlags=0, seat=0, link=0, hint=0, pmFlags=0, serverTime=49890, kept=0,
            override=49840, teleported=0, stepStart=49000, stepChange=0.0, oldTime=0, old=(0.0, 0.0, 0.0),
            errorTime=49950, cmdNumber=1000, prone=0, down=0, items=0, turn=0.0, step=0.0, stepNow=1, using=0,
            remote=0, dvars=((1, 0), (2, 0.1), (2, 1.0), (2, 16.0)))


def cmds(r, last, gaps):
    out, t = [], last
    while len(out) < 128:
        out.append((t, r.randrange(0, 65536)))
        t -= r.choice(gaps)
    return out


def start_of(p):
    """Where the snapshot leaves the player: the first origin of its state's generator (setup's second state)."""
    r = random.Random(p["seed"])
    for _ in range(9):
        r.random()
    return [r.uniform(-900, 900) for _ in range(3)]


def params():
    r = random.Random(0x140123A90)
    out = []

    def add(gaps=(4, 8), last=50000, **kw):
        out.append(dict(BASE, cmds=cmds(r, last, gaps), **kw))

    for camera in (0, 1, 2, 3):
        for mode, reel, inited in ((0, 1, 1), (2, 1, 1), (2, 0, 1), (2, 1, 0)):
            add(camera=camera, reelMode=mode, reel=reel, inited=inited)
    for lerp in (0.0, 0.3, 1.0):
        add(demoType=1, lerp=lerp)
        add(otherFlags=2, lerp=lerp)
    for d in (None, (1, 1), (1, 0), (8, "1"), (8, "0")):
        add(dvars=(d,) + BASE["dvars"][1:])
    for n in (0, 1, 100, 126, 127, 128, 0x7FFFFFFE):
        add(cmdNumber=n)
    for last in (49899, 49900, 49901, 49950):
        add(last=last)
        add(last=last, teleported=1)
    for gaps in ((0, 1), (1,), (5,), (33,), (0, 3, -2)):
        for _ in range(4):
            add(gaps=gaps)
    for ground in (0, 0x3FD, 0x3FE, 0x3FF, 0x400):
        for override in (49890, 49840):
            for kept in (0, 20, 200):
                add(ground=ground, override=override, kept=kept)
    # prediction errors: the last frame ended where the snapshot starts, off by a little or a lot
    for miss in (0.0, 0.05, 0.0999, 0.11, 3.0, 500.0):
        for age in (49000, 49899, 49900, 49950, 50000, 50010):
            p = dict(BASE, seed=r.randrange(1 << 20), oldTime=49900, errorTime=age)
            p["old"] = tuple(x + miss * k for x, k in zip(start_of(p), (0.6, 0.0, 0.8)))
            out.append(dict(p, cmds=cmds(r, 50000, (4,))))
    for pm_type in (0, 1, 2, 5, 9, 0xA, 0xB):
        for link in (0, 4):
            for flags in (0, 0x4000):
                add(pmType=pm_type, link=link, eFlags=flags, items=3)
    for seat_ in (0, 1, 4, 5, -1):
        for turn in (0.0, 0.37, -33.0):
            for lean in (0.0, 0.5):
                add(eFlags=0x4000, seat=seat_, turn=turn, lean=lean, gaps=(16,))
    for using, remote in ((1, 0), (1, 1), (0, 1)):
        add(using=using, remote=remote)
    for prone, down in ((0, 0), (1, 0), (0, 1)):
        add(pmFlags=0x400, prone=prone, down=down, hint=prone)
    for step in (0.5, 0.99, 1.0, 7.0, 15.9, 40.0, -0.5, -7.0, -40.0):
        for start, change in ((49000, 0.0), (49950, 6.0), (49950, -6.0), (49995, 12.0), (50000, 3.0), (50100, 3.0)):
            add(step=step, stepStart=start, stepChange=change, stepNow=r.random() < 0.85,
                teleported=r.random() < 0.1, pmType=r.choice([0, 0, 0, 2]))
    kinds = [None, (2, 0.1), (6, 1), (8, "0.25"), (2, 0.0)]
    for a in kinds:
        for b in kinds:
            add(step=5.0, stepStart=49960, stepChange=4.0, dvars=(None, a, b, r.choice([(2, 16.0), (6, 3), (8, "2.5"), None])))
    for _ in range(300):
        p = dict(BASE, seed=r.randrange(1 << 20), pmType=r.choice([0, 0, 0, 1, 2, 5, 9]), ground=r.choice([5, 0x3FF, 0x3FE]),
                 override=r.choice([49890, 49840]), kept=r.choice([0, 8, 40]), eFlags=r.choice([0, 0, 0x4000]),
                 seat=r.randrange(0, 6), lean=r.choice([0.0, 1.0]), turn=r.choice([0.0, 1.25]), items=r.randrange(0, 4),
                 step=r.choice([0.0, r.uniform(-20, 20)]), stepStart=r.randrange(49850, 50001),
                 stepChange=r.uniform(-9, 9), using=r.random() < 0.2, remote=r.random() < 0.5,
                 cmdNumber=r.randrange(127, 1 << 20), pmFlags=r.choice([0, 0x400]))
        p["cmds"] = cmds(r, 50000 + r.randrange(-60, 30), r.choice([(1,), (1, 2), (4,), (5,), (8, 9), (16, 17), (0, 7)]))
        if r.random() < 0.6:
            p["oldTime"] = r.choice(p["cmds"][:24])[0]
            p["old"] = tuple(x + r.uniform(-30, 30) for x in start_of(p))
            p["errorTime"] = r.randrange(49850, 50001)
        out.append(p)
    return out


def atof(m, mu):
    text = bytes(m.read_cstr(m._arg(mu, 0, "q"))).decode()
    mu.reg_write(UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", float(text)))[0])


IMPORTS = {"api-ms-win-crt-convert-l1-1-0.dll!atof": (atof, 1)}
FAKES = {"Pmove": pmove, "CG_InterpolatePlayerState": interpolate, "CG_InterpolatePlayerStateViewAngles": lambda mu: 0,
         "CG_Vehicle_UsingVehicle": lambda mu: int(STATE["p"]["using"]),
         "CG_Vehicle_UsingRemoteControlVehicle": lambda mu: int(STATE["p"]["remote"]),
         "CG_Vehicle_SeatTransformForPlayer": seat, "CG_TouchItem": lambda mu: 0, "BG_AdjustPositionForMover": mover,
         "Demo_FreeCameraMove": lambda mu: 0, "Com_Error": lambda mu: 0}
OBSERVE = {"CG_InterpolatePlayerState": "i", "CG_InterpolatePlayerStateViewAngles": "iq", "CG_TouchItem": "iq",
           "CG_Vehicle_UsingVehicle": "ii", "CG_Vehicle_UsingRemoteControlVehicle": "ii", "Demo_FreeCameraMove": "i",
           "Com_Error": "is"}
CASES = [{"name": "CG_PredictPlayerState_Internal", "ret": "void", "builds": BUILDS, "inputs": [], "imports": IMPORTS,
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE,
                           "inputs": [{"args": [0], "setup": setup(b, p)} for p in params()]} for b in BUILDS}}]
