"""bgame/bg_weapons_view.cpp and cgame_mp/cg_view_mp.cpp (Store MP and ZM): BG_CalculateWeaponMovement, CG_KickAngles.

BG_CalculateWeaponMovement runs with the exe's own gun kick step; the other parts are faked and observed with the gun's
state as they find it. The inputs cover frames of every length around the 5 ms steps, kicks that settle in the first,
second or no step, each axis alone, the hip, the sights and between, and either output missing.

CG_KickAngles runs with the exe's own weapon helpers on weapons built here: every kind of centre speed, each stance, kicks
on either side of the centre, through it and past 10 degrees, frames of 0 to 40 ms.
"""
import random
import struct

from harness import OBJECTS
from test_bg_pmove import DEFS, NONE, VARIANTS, atof, f32, i32, va

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
CG = OBJECTS + 0x20000           # cg_t, to kickAngles
PS = CG + 0x480A8
WS, ORIGIN, ANGLES = OBJECTS + 0x1000, OBJECTS + 0x1100, OBJECTS + 0x1120
STATE = {}


def weapon(w, build, index, fields, variant):
    at, var = DEFS + 0x1000 * index, VARIANTS + 0x400 * index
    w.u64(va(build, "?bg_weaponVariantDefs@@3PAPAUWeaponVariantDef@@A") + 8 * index, var)
    w.u64(var + 0x10, at)
    w.u64(var + 0x30, NONE)
    w.u64(var + 0x38, NONE)
    for k, v in fields.items():
        w.write(at + k, v)
    for k, v in variant.items():
        w.write(var + k, v)


def part(name, writes):
    def fake(mu):
        m = STATE["m"]
        ws = m._arg(mu, 0, "q")
        m.observed.append((name, ws, m._arg(mu, 1, "q") if writes else 0, bytes(mu.mem_read(ws + 8, 0xA0))))
        m.program_write(ws + 0x84, f32(len(m.observed) * 0.5))  # each part leaves a trace for the next to see
        return 0
    return fake


def movement_setup(build, p):
    def run(w):
        STATE.update(m=w.m)
        weapon(w, build, 1, {0x808: bytes([p["sights"]]), 0x7CC: f32(*p["most"]), 0x9E4: f32(*p["ads"]), 0xA38: f32(*p["hip"])}, {})
        w.write(PS + 0x1B8, i32(1))
        w.write(PS + 0x1E0, f32(p["frac"]))
        w.write(WS, struct.pack("<Q", PS) + f32(120.0, p["time"], 0.5) + i32(1000, 900))
        w.write(WS + 0x48, f32(*p["angles"], 0.0, *p["speeds"], 0.0))
    return run


def movement_params():
    r, out = random.Random(0x140660010), []
    base = {"sights": 1, "most": (20.0, 25.0), "ads": (900.0, 600.0, 14.0, 20.0), "hip": (700.0, 400.0, 9.0, 30.0), "frac": 0.0,
            "time": 0.016, "angles": (0.0, 0.0), "speeds": (120.0, -60.0), "origin": 1, "out": 1}

    def add(**kw):
        out.append(dict(base, **kw))
    for time in (0.0, 0.001, 0.004, 0.005, 0.0050001, 0.006, 0.01, 0.016, 0.033, 0.2, 1.0, -0.01):
        for speeds in ((120.0, -60.0), (0.5, 0.5), (0.0, 80.0), (80.0, 0.0), (900.0, -900.0)):
            for frac in (0.0, 0.4, 1.0):
                add(time=time, speeds=speeds, frac=frac)
    for sights in (0, 1):
        for origin in (0, 1):
            for angles in (0, 1):
                add(sights=sights, origin=origin, out=angles)
    for _ in range(200):
        add(time=r.choice([0.001, 0.002, 0.007, 0.016, r.uniform(0, 0.05)]), frac=r.random(),
            angles=(r.uniform(-30, 30), r.uniform(-1, 1)), speeds=(r.uniform(-500, 500), r.uniform(-3, 3)),
            most=(r.uniform(1, 25), r.uniform(1, 25)))
    return out


PARTS = {"BG_CalculateWeaponMovement_Base": part("base", 0), "BG_CalculateWeaponMovement_Sway": part("sway", 0),
         "BG_CalculateWeaponMovement_Bob": part("bob", 0), "BG_SetWeaponMovementAngles": part("angles", 1),
         "BG_SetWeaponMovementOrigin": part("origin", 1)}


def kick_setup(build, p):
    def run(w):
        for k in range(3):
            weapon(w, build, k, {0x48: i32(p["fire"]), 0x81F: bytes([p["dual"]]), 0x858: i32(2), 0xA64: f32(0.7 * k, 1.3)},
                   {0x268: f32(1500.0 + 100 * k, 1100.0 + 77 * k)})
        w.write(CG + 0x48088, i32(p["msec"]))
        w.write(PS + 0xC, i32(p["flags"]))
        w.write(PS + 0x1B8, i32(p["weapon"]))
        w.write(PS + 0x1D0, i32(*p["states"]))
        w.write(PS + 0x1E0, f32(p["frac"]))
        w.write(PS + 0x204, i32(p["height"]))
        w.write(CG + 0x6B69C, f32(*p["speeds"], *p["angles"]))
    return run


def kick_params():
    r, out = random.Random(0x14016B050), []
    base = {"fire": 0, "dual": 0, "msec": 16, "flags": 0, "weapon": 1, "states": (0, 0), "frac": 0.0, "height": 60,
            "speeds": (-40.0, 25.0, 0.0), "angles": (0.0, 0.0, 0.0)}

    def add(**kw):
        out.append(dict(base, **kw))
    for msec in (-5, 0, 1, 2, 4, 5, 6, 9, 10, 11, 16, 17, 33, 40):
        for frac in (0.0, 0.5, 0.51, 1.0):
            add(msec=msec, frac=frac)
            add(msec=msec, frac=frac, angles=(-3.0, 2.0, 0.5), speeds=(0.0, -20.0, 30.0))
    for height in (60, 40, 22, 11):
        for flags in (0, 1, 2, 0x200000):
            for fire in (0, 1, 8):
                for weapon_ in (0, 1):
                    add(height=height, flags=flags, fire=fire, weapon=weapon_, frac=1.0)
    for a in (0, 6, 7, 0x28):
        for b in (0, 6, 7, 0x28):
            for frac in (0.2, 0.9):
                add(dual=1, states=(a, b), frac=frac)
    for speed, angle in ((5000.0, 9.5), (-5000.0, -9.5), (2000.0, 0.0), (-3000.0, 0.01), (0.0, 0.0001), (0.0, -0.0), (1e-30, 0.0),
                         (0.0, 12.0), (0.0, -12.0), (4.0, 1e-20)):
        add(speeds=(speed, -speed, 0.0), angles=(angle, -angle, angle))
    for _ in range(250):
        add(msec=r.randrange(0, 40), frac=r.random(), fire=r.choice([0, 0, 8]), dual=r.random() < 0.3,
            states=(r.choice([0, 6]), r.choice([0, 6])), flags=r.choice([0, 1, 2]),
            speeds=tuple(r.choice([0.0, r.uniform(-300, 300)]) for _ in range(3)),
            angles=tuple(r.choice([0.0, r.uniform(-11, 11)]) for _ in range(3)))
    return out


IMPORTS = {"api-ms-win-crt-convert-l1-1-0.dll!atof": (atof, 1)}
CASES = [
    {"name": "BG_CalculateWeaponMovement", "ret": "void", "builds": BUILDS, "inputs": [], "imports": IMPORTS,
     "by_build": {b: {"fakes": PARTS,
                      "inputs": [{"args": [WS, ORIGIN if p["origin"] else 0, ANGLES if p["out"] else 0],
                                  "setup": movement_setup(b, p)} for p in movement_params()]} for b in BUILDS}},
    {"name": "CG_KickAngles", "ret": "void", "builds": BUILDS, "inputs": [], "imports": IMPORTS,
     "by_build": {b: {"inputs": [{"args": [CG], "setup": kick_setup(b, p)} for p in kick_params()]} for b in BUILDS}},
]
