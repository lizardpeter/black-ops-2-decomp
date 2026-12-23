"""bgame/ movement (Store MP): bg_dtp.cpp, bg_misc.cpp, bg_pmove.cpp's small functions, bg_vehicle.cpp's ground movement,
the collision cache's update and the riot shield's hits.

Every input builds the structures in OBJECTS; dvars are placed as each kind the inlined getters read (missing, float,
int, text). Calls into the rest of the exe are faked and noted with what they are given, vectors by value.
"""
import random
import struct

import symbols
from harness import OBJECTS
from test_bg_pmove import DEFS, IMPORTS, VARIANTS, atof, f32, i32, rd  # noqa: F401

# the addresses below are Store MP's; Zombies' and Campaign's are shown to be the same code (tools/match/twins.py)
BUILDS = ["t6mp_msstore"]

BUILD = "t6mp_msstore"
PS, PM, PML = OBJECTS, OBJECTS + 0x4000, OBJECTS + 0x6000
DVARS = OBJECTS + 0x7000
VS, GT, ES, VEH = OBJECTS + 0x18000, OBJECTS + 0x18100, OBJECTS + 0x18200, OBJECTS + 0x18400
CG = OBJECTS + 0x20000
STATE = {}


def va(name):
    hit = symbols.resolve(BUILD, name)
    assert hit, f"{name} not identified in {BUILD}"
    return hit[0]


class Setup:
    """The writer, the input's random numbers and the dvars placed so far."""

    def __init__(self, w, rnd):
        self.w, self.rnd, self.dvars = w, rnd, 0
        STATE.update(m=w.m, calls=random.Random(rnd.random()))

    def dvar(self, name, kind, value=0, more=()):
        """kind: None (not registered), 1 bool, 2 float, 6 int, 3 a vec2, 8 text."""
        at = DVARS + 0x80 * self.dvars
        self.dvars += 1
        self.w.u64(va(f"?{name}@@3PEBUdvar_t@@EB"), at if kind is not None else 0)
        if kind is None:
            return
        self.w.write(at + 0x18, i32(kind))
        if kind == 1:
            self.w.write(at + 0x20, bytes([value]))
        elif kind == 6:
            self.w.write(at + 0x20, i32(value))
        elif kind == 8:
            self.w.u64(at + 0x20, self.w.cstr(str(value)))
        else:
            self.w.write(at + 0x20, f32(value, *more))

    def flag(self, name, true=0.7):
        """A dvar read as a bool."""
        on = int(self.rnd.random() < true)
        kind = self.rnd.choice((1, 1, 1, 1, 1, 8, None))
        self.dvar(name, kind, on)

    def number(self, name, *values):
        """A dvar read as a float."""
        value = self.rnd.choice(values)
        kind = self.rnd.choice((2, 2, 2, 2, 2, 6, 8, None))
        self.dvar(name, kind, int(value) if kind == 6 else value)

    def floats(self, at, *ranges):
        self.w.write(at, f32(*(self.rnd.choice((0.0, self.rnd.uniform(-r, r), self.rnd.uniform(-r, r))) for r in ranges)))

    def ints(self, at, *choices):
        self.w.write(at, i32(*(self.rnd.choice(c) for c in choices)))


def floats(mu, at, n):
    return bytes(mu.mem_read(at, 4 * n))


def noted(name, spec, result=None):
    """A fake that notes its arguments: letters as `observe`'s, or a count of floats a pointer leads to. result: a
    function of the input's random numbers."""
    def fake(mu):
        m = STATE["m"]
        out = [name]
        for i, kind in enumerate(spec):
            if kind == "x":
                continue
            raw = m._arg(mu, i, "f" if kind == "f" else "q")
            out.append(floats(mu, raw, kind) if isinstance(kind, int) else m.read_cstr(raw) if kind == "s" else
                       raw & {"q": (1 << 64) - 1, "b": 0xFF}.get(kind, 0xFFFFFFFF))
        m.observed.append(tuple(out))
        return result(STATE["calls"]) if result else 0
    return fake


def case(name, ret, args, setup, count=300, fakes=None):
    """setup(s) places an input and may return the arguments that depend on it."""
    symbol_seed = name

    def make(n):
        rnd = random.Random(f"{symbol_seed} {n}")
        given = args(rnd) if callable(args) else args
        seed = rnd.random()
        return {"args": given, "setup": lambda w: setup(Setup(w, random.Random(seed)))}
    return {"name": name, "ret": ret, "builds": [BUILD], "imports": IMPORTS, "fakes": fakes or {},
            "inputs": [make(n) for n in range(count)]}


def weapon(s, index, fields):
    at, variant = DEFS + 0x1000 * index, VARIANTS + 0x400 * index
    s.w.u64(va("?bg_weaponVariantDefs@@3PAPAUWeaponVariantDef@@A") + 8 * index, variant)
    s.w.u64(variant + 0x10, at)
    for k, v in fields.items():
        s.w.write(at + k, v)


# bg_dtp.cpp

def dtp_setup(s):
    r = s.rnd
    s.w.u64(PM, PS)
    s.ints(PM + 8, (0, 5, 300, 5000, 5000, 100000))
    s.ints(PS + 0xC, (0x200000, 0x200000, 0, 0xFFDFFFFF, -1))
    s.floats(PS + 0x34, 200, 200, 200)
    s.ints(PS + 0xC0, (0, 77))
    s.ints(PS + 0x4B8, (0, 1))
    s.ints(PS + 0x4D4, (0, 1, 4500, 4700, 4701, 4999, 5200))
    s.ints(PS + 0x5B8, (-1, 0, 1, 1, 2, 3))
    s.flag("dtp", 0.85)
    s.flag("dtp_new_trajectory", 0.6)
    s.number("dtp_post_move_pause", 300.0, 300.0, 0.0, 4999.0, 299.9, -50.5)
    assert r


# bg_pmove.cpp

HEIGHTS = (0x16, 0x16, 0x28, 0x28, 0xB, 0x3C, 0, 0x17)


def stance_setup(s):
    s.ints(PS + 0x204, HEIGHTS)
    s.ints(PS + 0x5B8, (-1, 0, 1, 2, 3, 4))


def bob_setup(s):
    s.w.u64(PM, PS)
    s.ints(PML + 0x28, (0, 1, 8, 16, 33, 66, -3))
    s.ints(PS + 0xC, (0, 0x8000, 0x8000, 0x200000, 0x208000, 0x7FFF, 0x10000))
    s.w.write(PS + 0x10, struct.pack("<q", s.rnd.choice((0, 0, 0x1000000, 0x1000000, 0xFFFFFF, 1 << 40, 0x2000000))))
    s.ints(PS + 0x1B8, (0, 1, 2, 0x10001))
    s.ints(PS + 0x204, HEIGHTS)
    s.ints(PS + 0x5B8, (0, 1, 3, 3, 4, 5))
    for k in range(3):
        weapon(s, k, {o: f32(s.rnd.uniform(0.1, 2.5)) for o in (0x3F0, 0x414, 0x468)})


def charge_clear_setup(s):
    s.ints(PS + 0xC, (0x20000, -1, 0, 0x60004))
    s.ints(PS + 0x530, (0, 4, 0x3FF), (0, 100), (0, 250))
    s.floats(PS + 0x34, 300, 300, 300)
    s.flag("player_bayonetLaunchProof", 0.85)
    s.number("player_bayonetLaunchZCap", 100.0, 40.0, 0.0, -20.0)


def charge_setup(s):
    s.w.u64(PM, PS)
    s.ints(PS + 4, (0, 0, 0, 0, 0, 1, 2))
    s.ints(PS + 0xC, (0x20000, 0x20000, 0x20000, 0x20000, 0x20001, 0x20004, 0x20008, 0, 0x10000))
    s.ints(PS + 0xFC, (0, 0, 0, 0, 0xFF, 0x100, 0x200, 0x400))
    s.ints(PS + 0xA4, (0x3FF, 0x3FF, 0x3FF, 0x3FF, 0, 0x3FE))
    s.ints(PS + 0x94, (190, 190, 0, 50, 320))
    s.floats(PS + 0x34, 300, 300, 300)
    s.flag("tu7_clampMeleeChargeJumping", 0.9)
    s.flag("tu7_clampMeleeChargeHorzLaunch", 0.8)
    s.number("tu7_clampMeleeChargeJumpingMaxZVel", 50.0, 0.0, -100.0, 7.5)


def max_speed_setup(s):
    r = s.rnd
    s.w.u64(PM, PS)
    s.w.write(PM + 0x2C, struct.pack("<bb", r.choice((0, 0, 1, 127, -1, -127, -128)), r.choice((0, 0, 1, 127, -127))))
    s.ints(PS + 0xC, (0, 0, 0, 0x40, 0x8000, 0xBF))
    s.ints(PS + 0x94, (190, 190, 0, 212, 1000))
    s.w.write(PS + 0x1B8, i32(r.choice((0, 1, 1, 2, 2, 0x102, 0x100, 0x20000))))
    s.w.write(PS + 0x50C, f32(r.choice((1.0, 1.0, 0.85, 1.07, 0.0))))
    for k in range(3):
        weapon(s, k, {0x758: f32(r.choice((0.95, 0.9, 1.0, 0.0, -1.0)))})
    s.number("player_strafeSpeedScale", 0.8, 0.8, 1.0, 0.333)
    s.number("player_backSpeedScale", 0.7, 0.7, 1.0, 0.1)


SCALES = {"PM_GetMoveSpeedScale": noted("move scale", "qq", lambda r: r.uniform(0.5, 1.2)),
          "PM_CmdScaleForStance": noted("stance scale", "q", lambda r: r.uniform(0.2, 1.0)),
          "BG_GetADSMoveSpeedScale": noted("sights scale", "i", lambda r: r.uniform(0.2, 1.0))}


# bg_misc.cpp

def hud_setup(s):
    r = s.rnd
    s.w.write(ES + 0x18, bytes(r.choice((0, 255, r.randrange(256))) for _ in range(8)))
    s.ints(ES + 0x20, (0, 1000, 1000, 990, 2147480000))
    s.w.write(ES + 0x54, struct.pack("<h", r.choice((0, -5, 1, 7, 250, 250, 1000, 1000, 32767, 32767))))


SHOCKS = ("default", "flashbang", "x" * 70, "")


def shock_text(mu):
    m = STATE["m"]
    m.observed.append(("load", m.read_cstr(m._arg(mu, 0, "q"))))
    return PM if STATE["calls"].random() < 0.6 else 0


def shock_dvars(mu):
    m = STATE["m"]
    # not the second argument, which the Store's callee never reads and its caller leaves unset (14046DA7D writes RDX first)
    names, count = m._arg(mu, 0, "q"), m._arg(mu, 2, "i") & 0xFFFFFFFF
    m.observed.append(("dvars", count, tuple(m.read_cstr(rd(mu, names + 8 * i, "<Q")) for i in range(min(count, 64))),
                       m._arg(mu, 3, "q"), m.read_cstr(m._arg(mu, 4, "q"))))
    return STATE["calls"].randrange(3)


# cg_weapons.cpp: the shield

def shield_setup(s):
    r = s.rnd
    for name in ("bg_shieldHitEncodeWidthVM", "bg_shieldHitEncodeHeightVM"):
        s.dvar(name, r.choice((3, 3, 3, 3, None)), r.uniform(-20, 0), (r.uniform(0, 20),))
    s.floats(CG + 0x4D924, 4000, 4000, 900)
    s.floats(CG + 0x4D934, *[1] * 9)


# bg_vehicle.cpp

def clip_setup(s):
    s.floats(VS + 0x1C, 500, 500, 90)
    s.floats(VS + 0x8C, 1, 1, 1)
    s.number("bg_vehicle_overclip", 1.001, 1.0, 1.05, 0.0)


def ground_move_setup(s):
    s.ints(VS, (0, 33))
    s.floats(VS + 0x1C, 500, 500, 90)
    if s.rnd.random() < 0.15:
        s.w.write(VS + 0x1C, f32(0.0, 0.0, s.rnd.choice((0.0, 5.0, -30.0))))
    s.floats(VS + 0x8C, 0.4, 0.4, 1)
    if s.rnd.random() < 0.3:
        s.w.write(VS + 0x8C, f32(0.0, 0.0, 1.0))
    s.number("bg_vehicle_overclip", 1.001, 1.0, 1.05, 0.0)


def slide(mu):
    m = STATE["m"]
    m.observed.append(("slide", *(m._arg(mu, i, "q") for i in range(3)), *(m._arg(mu, i, "q") & 0xFFFFFFFF for i in (3, 4)),
                       floats(mu, VS + 0x1C, 3)))
    return 0


TRACE = (0x140190530, 0x1403E4520)  # what pmoveHandlers' two rows trace with


def ground_trace_setup(s):
    r = s.rnd
    s.w.u64(PM, PS)
    s.w.write(PM + 0x260, bytes([r.randrange(2)]))
    s.w.u64(PM + 0x270, OBJECTS + 0x19000)  # the cache's table, whose update is faked below
    s.w.u64(OBJECTS + 0x19028, 0x1404F0000)
    s.ints(PM + 0x2F0, (0, 3, 300))
    s.ints(VS, (0, 33, 1000))
    s.floats(VS + 4, 5000, 5000, 900)
    s.floats(VS + 0x68, 60, 60, 60, 60, 60, 60)
    s.ints(VS + 0x88, (0x820011, 1))
    s.w.write(GT, bytes([0xAB]) * 0x60)
    s.w.write(va("?g_num_server_trace_calls@@3HA"), i32(7, 9))
    s.number("bg_vehicle_trace_offset", 0.25, 10.0, 0.0)
    s.number("bg_vehicle_ground_min_normal", 0.7, 0.3, 0.0)


def trace(mu):
    m, r = STATE["m"], STATE["calls"]
    context = m._arg(mu, 7, "q")
    m.observed.append(("trace", m._arg(mu, 0, "q"), *(floats(mu, m._arg(mu, i, "q"), 3) for i in range(1, 5)),
                       *(m._arg(mu, i, "q") & 0xFFFFFFFF for i in (5, 6)),
                       # the context, without the padding after mask and nprims
                       *(bytes(mu.mem_read(context + o, n)) for o, n in ((0, 4), (8, 12), (24, 40)))))
    m.program_write(m._arg(mu, 0, "q"), f32(r.uniform(-1, 1), r.uniform(-1, 1), r.uniform(0, 1), 0.0,
                                             r.choice((1.0, 1.0, 0.0, r.random(), r.random()))))
    m.program_write(m._arg(mu, 0, "q") + 0x2A, bytes([r.random() < 0.3, 0, r.random() < 0.5]))
    return 0


def correct(mu):
    m, r = STATE["m"], STATE["calls"]
    m.observed.append(("all solid", *(m._arg(mu, i, "q") for i in range(3)), floats(mu, m._arg(mu, 2, "q") + 0x40, 3)))
    if r.random() < 0.5:  # it traces again
        m.program_write(m._arg(mu, 2, "q") + 0x10, f32(r.choice((1.0, 0.25, r.random()))))
    return r.randrange(2)


def update_args(r):
    vec = [f32(*(r.choice((0.0, -0.0, r.uniform(-900, 900))) for _ in range(3))) for _ in range(2)]
    if r.random() < 0.1:
        vec[1] = vec[0]
    return [PM, *vec, f32(*(r.uniform(-60, 0) for _ in range(3))), f32(*(r.uniform(0, 80) for _ in range(3))),
            r.choice((0x820011, 1, -1))]


def update_setup(s):
    s.w.u64(PM, OBJECTS + 0x19000)
    s.w.u64(OBJECTS + 0x19028, 0x1404F0000)


# any address will do for a virtual function that only the made-up table points to
CACHE_UPDATE = {0x1404F0000: noted("gather", ["q", 3, 3, "i", 3])}


def vehicle_state_setup(s):
    r = s.rnd
    s.floats(PS + 0x104, 5000, 5000, 900, 180, 180, 180, 500, 500, 90, 4, 4, 4, 40, 40)
    s.ints(PS + 0x14C, (0, 1, 33), (0, 0x12345, 0x8001, -1))
    s.w.write(ES, bytes(r.randrange(256) for _ in range(0xF8)))
    s.w.write(ES + 0xD8, struct.pack("<h", r.choice((0xC, 0xC, 0xE, 0))))
    s.ints(VEH + 0x664, (0, 1))
    s.ints(VEH + 0x688, (0, 1, 1))


HANDLERS = {0x14063F9C0: noted("client", "iq", lambda r: VEH), 0x14063F980: noted("server", "iq", lambda r: VEH)}

CASES = [
    case("Dtp_Interrupt", "void", [PM], dtp_setup, 120),
    case("Dtp_CanMove", "int", [PM], dtp_setup, 400),
    case("PM_GetEffectiveStance", "int", [PS], stance_setup, 80),
    case("BG_CalcBob", "int", lambda r: [PM, PML, r.randrange(-1, 256), ("f", r.uniform(0.05, 0.6))], bob_setup),
    case("PM_MeleeChargeClear", "void", [PS], charge_clear_setup, 150),
    case("PM_IsValidCharge", "bool", [PM], charge_setup, 600),
    case("PM_GetMaxSpeed", "float", lambda r: [PM, r.choice((0, 0, 1)), r.choice((0, 0, 1))], max_speed_setup, 500, SCALES),
    case("BG_LerpHudColors", "void", lambda r: [ES, r.choice((1000, 999, 1001, 1100, 1249, 1250, 3000, r.randrange(2000))), OBJECTS + 0x18300],
         hud_setup),
    case("BG_LoadShellShockDvars", "int", lambda r: [r.choice(SHOCKS).encode() + b"\0"], lambda s: None, 60,
         {"Com_LoadRawTextFile": shock_text, "Com_LoadDvarsFromBufferOptional": shock_dvars}),
    case("CG_ViewmodelShieldHitPosition", "void", lambda r: [0, CG, r.randrange(256) | r.choice((0, 0x7F00)), b"\0" * 12, b"\x55"],
         shield_setup),
    case("BG_VehicleClipVelocity", "void", [VS + 0x1C, VS + 0x8C, VS + 0x4C], clip_setup, 150),
    case("BG_VehicleGroundMove", "void", lambda r: [PM, VS, GT, r.choice((0, 0, 1)), ("f", r.uniform(0, 0.05))], ground_move_setup, 400,
         {"BG_VehicleStepSlideMove": slide}),
    case("BG_VehicleGroundTrace", "void", [PM, VS, GT, ("f", 0.05)], ground_trace_setup, 400,
         {TRACE[0]: trace, TRACE[1]: trace, "BG_VehicleCorrectAllSolid": correct, **CACHE_UPDATE}),
    case("BG_PlayerStateToVehicleState", "void", lambda r: [0, PS, ES, r.randrange(3), r.randrange(2)], vehicle_state_setup, 200,
         {**HANDLERS, "BG_CalculateRotorArms": noted("rotors", ["q", 3, 3, 3, "q", "i"])}),
    case("?update@?$colgeom_visitor_inlined_t@$0BCM@@@QEAAXAEBTvec3_t@@000H@Z", "void", update_args, update_setup, 200, CACHE_UPDATE),
]
