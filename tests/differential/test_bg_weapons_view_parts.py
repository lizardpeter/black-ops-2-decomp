"""bgame/bg_weapons_view.cpp's parts (Store MP): the gun's recoil step, bob, idle wander, damage kick, and the angles and
origin made from them.

The weapon helpers of bg_weapons_util.cpp are faked, with results that change from call to call; the exe's own
AnglesToAxis and sine run for both. The inputs cover the hip, the sights and between, every stance and way of moving, each
dvar as every kind its getter reads, and each spring step on both sides of its stops.
"""
import math
import struct

from unicorn.x86_const import UC_X86_REG_XMM0

from harness import OBJECTS
from test_bg_movement import PS, case, f32, i32, noted, weapon
from test_bg_pmove import IMPORTS

WS, OUT, ANGLE, SPEED = OBJECTS + 0x1C000, OBJECTS + 0x1C100, OBJECTS + 0x1C120, OBJECTS + 0x1C124


def sinf(m, mu):
    x = struct.unpack("<f", struct.pack("<I", mu.reg_read(UC_X86_REG_XMM0) & 0xFFFFFFFF))[0]
    mu.reg_write(UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", math.sin(x)))[0])


IMPORTS = dict(IMPORTS, **{"api-ms-win-crt-math-l1-1-0.dll!sinf": (sinf, 0)})
HELPERS = {
    "BG_GetViewmodelWeaponIndex": noted("weapon", "q", lambda r: r.choice((1, 2, 0x10302))),
    "BG_GetOverlayReticle": noted("reticle", "i", lambda r: r.choice((0, 0, 1, 2))),
    "BG_IsLaserSight": noted("laser", "i", lambda r: r.randrange(2)),
    "BG_GetHipIdleAmount": noted("hip idle", "i", lambda r: r.choice((0.0, 80.0, r.uniform(0, 100)))),
    "BG_GetADSIdleAmount": noted("sights idle", "i", lambda r: r.choice((0.0, 5.0, r.uniform(0, 100)))),
}


def state(s):
    """The gun, its player and three weapons."""
    r = s.rnd
    s.w.u64(WS, PS)
    s.w.write(WS + 8, f32(r.choice((0.0, 190.0, r.uniform(0, 300))), r.choice((0.016, 0.008, 0.05, 1.0)),
                          r.choice((1.0, 0.0, 0.4, 0.6, 0.41, 0.59, r.random()))))
    damage = r.choice((0, 1000, 1000, 1000, 1000))
    elapsed = r.choice((-20, 0, 1, 49, 50, 51, 99, 100, 101, 249, 250, 251, 499, 500, 501, r.randrange(600), r.randrange(300)))
    s.w.write(WS + 0x14, i32(damage + elapsed, damage))
    s.floats(WS + 0x1C, 20, 20)
    s.floats(WS + 0x30, *[10] * 21)
    s.floats(WS + 0x9C, 5, 5, 5)
    s.w.write(WS + 0xA8, bytes([r.random() < 0.4]))
    s.w.write(OUT, f32(*(r.uniform(-9, 9) for _ in range(3))))
    s.ints(PS + 8, (0, 1, 64, 128, 255, 0x1FF, r.randrange(256)))
    s.ints(PS + 0xC, (0, 0, 0x8000, 0x8000, 0x200000, 0x208000, 0x7FFF))
    s.ints(PS + 0x5C, (0, 1, 5000, r.randrange(100000), -3))
    s.w.write(PS + 0x90, f32(r.choice((0.0, 0.0, 1.0, -1.0, 0.3, r.uniform(-1, 1)))))
    s.ints(PS + 0xFC, (0, 4, 8, 0xC, 0x10))
    s.ints(PS + 0x1B8, (1, 2, 0x201))
    s.w.write(PS + 0x1E0, f32(r.choice((0.0, 0.0, 1.0, 0.5, 0.49, r.random(), r.random()))))
    s.ints(PS + 0x204, (0x3C, 0x3C, 0x28, 0xB, 0x16))
    s.ints(PS + 0x5B8, (0, 0, 1, 3, 4, 5))
    for k in range(3):
        weapon(s, k, {0x40C: f32(r.uniform(0, 2), r.uniform(0, 2)), 0x460: f32(r.uniform(0, 2), r.uniform(0, 2)),
                      0x774: f32(r.choice((1.0, 0.1, 0.0, r.random()))), 0x7C4: f32(0.4 + 0.1 * k, 0.4 - 0.1 * k),
                      0x808: bytes([r.random() < 0.7])})
    s.flag("bg_useClientDamageKick", 0.6)
    s.flag("bg_serverDelayDamageKickForPing", 0.6)
    s.number("bg_weaponBobLag", 0.25, 0.0, -0.3)
    s.number("bg_weaponBobAmplitudeBaseLaser", 0.16, 0.1)
    s.number("bg_weaponBobAmplitudeRoll", 1.5, 0.3)
    s.number("bg_weaponBobAmplitudeRollLaser", 1.2, 0.6)
    s.number("bg_weaponBobMax", 8.0, 8.0, 1.0, 0.05)
    for name in ("Swimming", "Dtp", "Prone", "Ducked", "Sprinting", "Standing"):
        s.dvar("bg_weaponBobAmplitude" + name, r.choice((3, 3, 3, 3, None)), r.uniform(0, 0.2), (r.uniform(0, 0.2),))


def recoil_args(r):
    most, speed_most = r.choice((20.0, 5.0)), r.choice((600.0, 200.0))
    return [ANGLE, SPEED, ("f", r.choice((0.005, 0.001, 0.05))), ("f", most), ("f", r.choice((900.0, 0.0, 2500.0))), ("f", speed_most),
            ("f", r.choice((14.0, 0.0, 6.5))), ("f", r.choice((20.0, 0.0, 300.0)))]


def recoil(s):
    r = s.rnd
    s.w.write(ANGLE, f32(r.choice((0.0, 0.2, -0.2, 0.25, 4.9, -4.9, 30.0, -30.0, r.uniform(-20, 20), r.uniform(-1, 1))),
                         r.choice((0.0, 0.9, -0.9, 1.0, 100.0, -100.0, 2000.0, -2000.0, r.uniform(-9, 9), r.uniform(-300, 300)))))


def bob_args(r):
    return [PS, ("f", r.uniform(-1, 20)), ("f", r.choice((0.0, 30.0, 190.0, r.uniform(0, 60))))]


def angle_parts():
    """BG_SetWeaponMovementAngles' two last steps, faked: each changes the angles it is given."""
    from test_bg_movement import STATE, floats

    def part(name):
        def fake(mu):
            m = STATE["m"]
            ws, angles = m._arg(mu, 0, "q"), m._arg(mu, 1, "q")
            m.observed.append((name, ws, angles, floats(mu, angles, 3)))
            m.program_write(angles, f32(STATE["calls"].uniform(-5, 5)))
            return 0
        return fake
    return {"BG_ComputeAndApplyWeaponMovement_IdleAngles": part("idle"),
            "BG_ComputeAndApplyWeaponMovement_DamageKickAngles": part("kick")}


def helpers(*names):
    return {n: HELPERS[n] for n in names}


CASES = [
    case("BG_CalculateWeaponMovement_GunRecoil_SingleAngle", "bool", recoil_args, recoil, 800),
    case("BG_CalculateWeaponMovement_VerticalBobFactor", "float", bob_args, state, 400),
    case("BG_CalculateWeaponMovement_HorizontalBobFactor", "float", bob_args, state, 400),
    case("BG_CalculateWeaponMovement_Bob", "void", [WS], state, 400,
         dict(helpers("BG_GetViewmodelWeaponIndex", "BG_IsLaserSight"),
              BG_CalculateWeaponMovement_VerticalBobFactor=noted("up", "qff", lambda r: r.uniform(-9, 9)),
              BG_CalculateWeaponMovement_HorizontalBobFactor=noted("aside", "qff", lambda r: r.choice((0.0, -0.0, r.uniform(-9, 9), r.uniform(-9, 9)))))),
    case("BG_ComputeAndApplyWeaponMovement_IdleAngles", "void", [WS, OUT], state, 400,
         helpers("BG_GetViewmodelWeaponIndex", "BG_GetOverlayReticle", "BG_GetHipIdleAmount", "BG_GetADSIdleAmount")),
    case("BG_ComputeAndApplyWeaponMovement_DamageKickAngles", "void", [WS, OUT], state, 800,
         helpers("BG_GetViewmodelWeaponIndex", "BG_GetOverlayReticle")),
    case("BG_SetWeaponMovementAngles", "void", [WS, OUT], state, 400,
         dict(helpers("BG_GetViewmodelWeaponIndex", "BG_GetOverlayReticle"), **angle_parts())),
    case("BG_SetWeaponMovementOrigin", "void", [WS, OUT], state, 400),
]
for c in CASES:
    c["imports"] = IMPORTS
