"""bgame/bg_pmove.cpp and bgame/bg_weapons.cpp (Store MP and ZM): Pmove and PM_Weapon_WeaponTimeAdjust.

Pmove: PmoveSingle's fake moves commandTime to the command's time and the origin with it, so the split of long commands,
the 150 ms cap and what oldcmd holds all show; the mover functions' fakes note their arguments and the collision input.
The inputs cover each kind of ground, movers changed and kept, the two seconds in the air, commands that are old, on
time, long and far ahead, each handler, and the pitch dvar's types.

PM_Weapon_WeaponTimeAdjust runs with the exe's own weapon helpers on weapon definitions built here. The inputs cover
every weapon state with every perk and multiplier, both guns, steps shorter and longer than what is left, the fire types,
the burst delay, triggers held, released and pending, and the delayed action.
"""
import random
import struct

from unicorn.x86_const import UC_X86_REG_XMM0

import symbols
from harness import OBJECTS
from test_cl_input import floorf_import  # the recon calls floorf; the Store inlines it

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PS, PM, PML = OBJECTS, OBJECTS + 0x4000, OBJECTS + 0x6000
DVARS, VARIANTS, DEFS, NONE = OBJECTS + 0x7000, OBJECTS + 0x8000, OBJECTS + 0x10000, OBJECTS + 0x18000
# the dvar that lets a weapon's own count (+0x72C) say how many stacked rounds a pull fires: 14064A595, 140648135
STACK_COUNT_DVAR = {"t6mp_msstore": 0x14265CDA8, "t6zm_msstore": 0x14265AE28}
STATE = {}


def va(build, name):
    hit = symbols.resolve(build, name)
    assert hit, f"{name} not identified in {build}"
    return hit[0]


def f32(*x):
    return struct.pack(f"<{len(x)}f", *x)


def i32(*x):
    return struct.pack(f"<{len(x)}i", *((v + 0x80000000) % 0x100000000 - 0x80000000 for v in x))


def rd(mu, a, fmt):
    return struct.unpack(fmt, bytes(mu.mem_read(a, struct.calcsize(fmt))))[0]


def dvar(w, build, name, k, value):
    """value None: not registered yet; (type, value) otherwise."""
    at = DVARS + 0x100 * k
    w.u64(va(build, f"?{name}@@3PEBUdvar_t@@EB"), at if value is not None else 0)
    if value is None:
        return
    kind, v = value
    w.write(at + 0x18, i32(kind))
    if kind == 2:
        w.write(at + 0x20, f32(v))
    elif kind == 6:
        w.write(at + 0x20, i32(v))
    else:
        w.write(at + 0x80, str(v).encode() + b"\0")
        w.u64(at + 0x20, at + 0x80)


def atof(m, mu):
    text = bytes(m.read_cstr(m._arg(mu, 0, "q"))).decode()
    mu.reg_write(UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", float(text)))[0])


IMPORTS = {"api-ms-win-crt-math-l1-1-0.dll!floorf": (floorf_import, 0),
           "api-ms-win-crt-convert-l1-1-0.dll!atof": (atof, 1)}


# Pmove

def single(mu):
    m = STATE["m"]
    pm = m._arg(mu, 0, "q")
    t, old = rd(mu, pm + 8, "<i"), bytes(mu.mem_read(pm + 0x44, 0x3C))
    m.observed.append(("single", t, old, bytes(mu.mem_read(pm + 0x84, 4)), bytes(mu.mem_read(pm + 0x108, 4)),
                       rd(mu, pm + 0x268, "<Q") != 0))
    m.program_write(PS, i32(t))
    m.program_write(PS + 0x28, f32(rd(mu, PS + 0x28, "<f") + 0.25))
    return 0


def adjust(mu):
    m, p = STATE["m"], STATE["p"]
    origin, angles = m._arg(mu, 5, "q"), m._arg(mu, 6, "q")
    m.observed.append(("adjust", m._arg(mu, 0, "i") & 0xFF, *(m._arg(mu, i, "i") for i in range(1, 5)), origin,
                       bytes(mu.mem_read(angles, 12))))
    m.program_write(origin, f32(9.0, 8.0, 7.0))
    m.program_write(angles, f32(*(a + d for a, d in zip(p["angles"], p["turn"]))))
    return 0


def gjkcc(name):
    def fake(mu):
        m = STATE["m"]
        at = m._arg(mu, 0, "q")
        raw = bytes(mu.mem_read(at, 0x38))
        m.observed.append((name, raw[:5], raw[8:0x1C], raw[0x20:0x38], m._arg(mu, 1, "q"), bytes(mu.mem_read(PS + 0x28, 4))))
        return 0
    return fake


def movers(name, n):
    def fake(mu):
        m = STATE["m"]
        m.observed.append((name, m._arg(mu, 0, "i") & 0xFF, *(m._arg(mu, i, "i") for i in range(1, n - 1)),
                           m._arg(mu, n - 1, "i") & 0xFF))
        return 0
    return fake


def pmove_setup(build, p):
    def run(w):
        STATE.update(m=w.m, p=p)
        w.write(PS, i32(p["from"], p["type"]))
        w.write(PS + 0xC, i32(p["flags"]))
        w.write(PS + 0x28, f32(1.0, 2.0, 3.0))
        w.write(PS + 0x98, f32(10.0, -20.0, 30.0) + i32(p["ground"], p["mover"], p["stamp"]))
        w.write(PS + 0x1A0, i32(7))
        w.write(PS + 0x1F8, f32(*p["angles"]))
        w.u64(PM, PS)
        w.write(PM + 8, i32(p["to"]) + bytes(range(1, 0x39)))
        w.write(PM + 0x44, bytes(range(0x80, 0xBC)))
        w.write(PM + 0x84, i32(5))
        w.write(PM + 0x108, i32(6))
        w.write(PM + 0x260, bytes([p["handler"]]))
        w.write(PM + 0x264, i32(p["client"]))
        dvar(w, build, "bg_movingPlatformPitchScale", 0, p["scale"])
    return run


def pmove_params():
    r, out = random.Random(0x1406304F0), []
    base = {"from": 50000, "to": 50005, "type": 0, "flags": 0, "ground": 0x3FF, "mover": 40, "stamp": 49000,
            "angles": (5.0, 60.0, -7.0), "turn": (0.0, 0.0, 0.0), "handler": 0, "client": 0, "scale": (2, 1.0)}

    def add(**kw):
        out.append(dict(base, **kw))
    for ground in (0, 0x11, 0x12, 40, 41, 0x3FD, 0x3FE, 0x3FF, 0x400, -1):
        for stamp in (48004, 48005, 48006, 50004, 50005, 50006):
            add(ground=ground, stamp=stamp)
    for t in range(13):
        for flags in (0, 4, 8, 0x10):
            add(type=t, flags=flags, stamp=40000 if flags == 0x10 else 49000)
    for to in (49990, 49999, 50000, 50001, 50005, 50065, 50066, 50067, 50132, 50133, 50149, 50150, 50151, 50400):
        for handler in (0, 1, 2):
            add(to=to, handler=handler, client=handler)
    for scale in (None, (2, 0.0), (2, 0.4), (6, 3), (8, "0.75")):
        for turn in ((1.5, -2.5, 3.0), (200.0, -340.0, 1.0), (-179.9, 180.0, 0.0)):
            add(scale=scale, turn=turn)
    for _ in range(150):
        add(to=50000 + r.randrange(-20, 320), ground=r.choice([0, 30, 40, 0x3FE, 0x3FF]), stamp=r.randrange(47900, 50100),
            type=r.choice([0, 0, 0, 1, 2, 3, 0xB]), flags=r.choice([0, 0, 4]), handler=r.randrange(2),
            angles=tuple(r.uniform(-180, 180) for _ in range(3)), turn=tuple(r.uniform(-400, 400) for _ in range(3)),
            scale=(2, r.uniform(0, 2)))
    return out


PMOVE_FAKES = {"PmoveSingle": single, "BG_AdjustPositionForMover": adjust, "AdjustMovers": movers("AdjustMovers", 4),
               "RestoreMovers": movers("RestoreMovers", 3), "gjkcc_prolog": gjkcc("prolog"), "gjkcc_epilog": gjkcc("epilog")}


# PM_Weapon_WeaponTimeAdjust

PERKS = ("Switch", "Reload", "Rate", "Melee", "Toss", "EquipmentUse")
BITS = {"Switch": 0x16, "Reload": 0x14, "Rate": 0x34, "Melee": 0x13, "Toss": 0x15, "EquipmentUse": 0x10}


def weapon_def(w, build, index, fire, burst, slot, extra):
    at, variant = DEFS + 0x1000 * index, VARIANTS + 0x400 * index
    w.u64(va(build, "?bg_weaponVariantDefs@@3PAPAUWeaponVariantDef@@A") + 8 * index, variant)
    w.u64(variant + 0x10, at)
    w.u64(variant + 0x30, NONE)  # its attachments and their unique parts: none
    w.u64(variant + 0x38, NONE)
    w.write(at + 0x48, i32(fire))
    w.write(at + 0x7C, i32(0, slot))
    w.write(at + 0x650, i32(burst))
    for k, v in extra.items():
        w.write(at + k, v)


def timer_setup(build, p):
    def run(w):
        STATE.update(m=w.m, p=p)
        r = random.Random(p["seed"])
        extra = {0x95D: bytes([p["adsFire"]]), 0x34: i32(p["class"]), 0x590: bytes([p["wait"]]), 0x962: bytes([p["hold"]]),
                 0x81F: bytes([p["dual"]]), 0x858: i32(p["leftWeapon"]),
                 0x72C: i32(4)}
        for k in range(4):
            weapon_def(w, build, k, p["fire"], p["burst"], p["slots"][k], extra)
        left = p["left"]
        w.write(PS, i32(50000, p["type"]))
        w.write(PS + 0x10, struct.pack("<q", p["pending"]))
        w.write(PS + (0x54 if left else 0x4C), i32(p["time"], p["delay"]))
        w.write(PS + (0x4C if left else 0x54), i32(777, 888))
        w.write(PS + 0x6C, i32(p["kick"]))
        w.write(PS + 0x71, bytes([left]))
        w.write(PS + 0x1A4, i32(p["offhand"]))
        w.write(PS + 0x1B8, i32(p["weapon"]))
        states = (p["other"], p["state"]) if left else (p["state"], p["other"])
        w.write(PS + 0x1D0, i32(*states, *p["shots"]))
        for i in range(15):
            w.write(PS + 0x248 + 0x1C * i, i32(1 + i))
            w.write(PS + 0x3EC + 4 * i, i32(p["ammo"]))
            w.write(PS + 0x428 + 4 * i, i32(p["ammo"]))
        bits = 0
        for name in p["perks"]:
            bits |= 1 << BITS[name]
        w.write(PS + 0x548, struct.pack("<Q", bits))
        w.write(PS + 0x580, i32(*p["anims"]))
        w.u64(STACK_COUNT_DVAR[build], DVARS + 0x700)
        w.write(DVARS + 0x718, i32(1) + bytes([0, 0, 0, 0, 1]))
        w.u64(PM, PS)
        w.write(PM + 8, i32(50000 + p["msec"]) + struct.pack("<II", *p["buttons"]))
        w.write(PM + 0x20, i32(p["cmdWeapon"]))
        w.write(PM + 0x42, struct.pack("<H", p["input"]))
        w.write(PM + 0x44, i32(50000) + struct.pack("<II", *p["oldButtons"]))
        w.write(PML + 0x24, f32(p["msec"] * 0.001) + i32(p["msec"]))
        for k, name in enumerate(PERKS):
            if name != "Melee" or build == "t6mp_msstore":
                dvar(w, build, f"perk_weap{name}Multiplier", k, p["dvars"][k])
    return run


def timer_params():
    r, out = random.Random(0x14064A900), []
    half = tuple((2, 0.5 + 0.05 * k) for k in range(6))
    base = {"seed": 1, "fire": 0, "burst": 0, "slots": (0, 0, 0, 0), "adsFire": 0, "class": 0, "wait": 0, "hold": 0,
            "dual": 0, "leftWeapon": 3, "left": 0, "type": 0, "pending": 0, "time": 20, "delay": 0, "kick": 0, "offhand": 2, "weapon": 1,
            "state": 6, "other": 0, "shots": (3, 4), "ammo": 5, "perks": (), "anims": (5, 6), "msec": 5,
            "buttons": (0, 0), "oldButtons": (0, 0), "cmdWeapon": 1, "input": 0, "dvars": half}

    def add(**kw):
        out.append(dict(base, **kw))
    for state in range(0x42):
        for perks in ((), PERKS, ("Toss",), ("EquipmentUse",)):
            for time in (0, 3, 20):
                add(state=state, perks=perks, time=time, delay=r.choice([0, 4, 12]), slots=(0, r.choice([0, 3, 4]), r.choice([0, 3, 4]), 0),
                    msec=r.choice([1, 5, 16, 50]), kick=r.choice([0, 3, 60]), buttons=(r.choice([0, 0x80000000, 0x80000080]), 0),
                    shots=(r.randrange(4), r.randrange(4)), left=r.choice([0, 0, 0, 1]))
    for name, state in (("Reload", 0xB), ("Rate", 6), ("Switch", 1), ("Melee", 0x15), ("Toss", 0x16), ("EquipmentUse", 0x16)):
        k = PERKS.index(name)
        for value in (None, (2, 0.0), (2, 0.75), (2, 0.33), (2, -0.5), (6, 2), (6, 0), (8, "0.6"), (8, "0")):
            if value in ((2, 0.0), (6, 0), (8, "0")) and name not in ("Reload", "Rate"):
                continue  # only these two are guarded against 0; one unregistered dvar shows what the others do
            for msec in (1, 5, 16):
                for time in (4, 30):
                    add(state=state, perks=(name,), msec=msec, time=time, delay=r.choice([0, 40]),
                        dvars=half[:k] + (value,) + half[k + 1:], slots=(0, 0, 3 if name == "EquipmentUse" else 0, 0))
    for fire in range(10):
        for state in (0, 1, 2, 5, 6, 7, 8, 0xB, 0x12, 0x13, 0x15, 0x28, 0x29):
            for shots in ((0, 0), (1, 1), (2, 3), (5, 5)):
                for held in (0, 0x80000000):
                    add(fire=fire, state=state, shots=shots, time=r.choice([2, 5, 6]), burst=r.choice([0, 130]),
                        buttons=(held, 0), oldButtons=(held, 0), wait=r.choice([0, 1]), hold=r.choice([0, 1]),
                        class_=0, pending=r.choice([0, 0, 0x400, 0x800, 0xC00]), left=r.choice([0, 0, 1]), ammo=r.choice([0, 5]),
                        anims=r.choice([(5, 6), (0, 0), (0x400, 0x400), (0x405, 6), (0, 6), (5, 0)]), type=r.choice([0, 0, 9, 10]))
    for state in range(0x3A, 0x42):
        for held in (0, 0x80000000, 0x80000080, 0x80):
            for pending in (0, 0x400, 0x800, 0xC00):
                for dual in (0, 1):
                    add(state=state, buttons=(held, 0), pending=pending, dual=dual, input=r.choice([0, 9]), fire=r.choice([0, 1, 3]),
                        time=r.choice([0, 20]), delay=r.choice([0, 4]), shots=(r.randrange(3), r.randrange(3)))
    for fire in (0, 1, 6):  # a pull waiting to fire, with rounds left
        for pending in (0, 0x400, 0x800):
            for left in (0, 1):
                for state in (0, 6, 0x3C, 0x3F):
                    for shots in ((1, 1), (2, 0), (0, 2)):
                        for time in (0, 9, 60):
                            add(fire=fire, pending=pending, left=left, state=state, shots=shots, time=time, dual=1,
                                other=r.choice([0, 0x3D]), buttons=(r.choice([0, 0xFFFFFFFF]), 0))
    for left in (0, 1):  # the idle animation starting again for each gun
        for anims in ((0, 0), (0x400, 7), (7, 0x400), (7, 7), (0x407, 0x407)):
            for fire in (0, 3):
                add(left=left, anims=anims, fire=fire, time=2, wait=1, burst=0, buttons=(0xFFFFFFFF, 0),
                    oldButtons=(0xFFFFFFFF, 0), shots=(0, 0) if fire else (2, 2))
    for _ in range(400):
        add(seed=r.randrange(1 << 20), fire=r.randrange(10), burst=r.choice([0, 90]), slots=tuple(r.choice([0, 1, 3, 4]) for _ in range(4)),
            adsFire=r.randrange(2), wait=r.randrange(2), hold=r.randrange(2), dual=r.randrange(2), left=r.randrange(2),
            pending=r.choice([0, 0x400, 0x800]), time=r.randrange(0, 40), delay=r.choice([0, r.randrange(1, 40)]), kick=r.randrange(0, 30),
            weapon=r.randrange(0, 4), offhand=r.randrange(0, 4), state=r.randrange(0, 0x42), other=r.randrange(0, 0x42),
            shots=(r.randrange(4), r.randrange(4)), ammo=r.choice([0, 1, 9]), perks=tuple(n for n in PERKS if r.random() < 0.5),
            anims=(r.choice([0, 0x400, 3]), r.choice([0, 0x400, 3])), msec=r.randrange(1, 67), buttons=(r.getrandbits(32), 0),
            oldButtons=(r.getrandbits(32), 0), cmdWeapon=r.randrange(0, 4), input=r.choice([0, 1]), **{"class": r.choice([0, 1, 6])})
    return out


CASES = [
    {"name": "Pmove", "ret": "void", "builds": BUILDS, "inputs": [], "imports": IMPORTS,
     "by_build": {b: {"fakes": PMOVE_FAKES,
                      "inputs": [{"args": [PM], "setup": pmove_setup(b, p)} for p in pmove_params()]} for b in BUILDS}},
    {"name": "PM_Weapon_WeaponTimeAdjust", "ret": "int", "builds": BUILDS, "inputs": [], "imports": IMPORTS,
     "by_build": {b: {"fakes": {"PM_Weapon_FinishRechamber": lambda mu: 0}, "observe": {"PM_Weapon_FinishRechamber": "q"},
                      "inputs": [{"args": [PM, PML], "setup": timer_setup(b, p)} for p in timer_params()]} for b in BUILDS}},
]
