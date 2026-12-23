"""bgame/bg_animation.cpp, bg_animconditions.cpp and bg_vehicleinfo_load_obj.cpp (Store MP).

The animations are a few of the 1024 of bgsAnim_s, placed where bgs (thread-local) points; the string compare is the
exe's own. The condition functions both tables hold are faked by address and noted in order.
"""
import struct

from harness import OBJECTS, TLS_BLOCK
from test_bg_movement import ES, PM, PS, STATE, case, f32, floats, i32, noted, va
from test_bg_pmove import IMPORTS
from test_lui_cod_fileio import IMPORTS as TOLOWER

# the addresses below are Store MP's; Zombies' and Campaign's are shown to be the same code (tools/match/twins.py)
BUILDS = ["t6mp_msstore"]

IMPORTS = dict(IMPORTS, **TOLOWER)
BGS, ANIMS = OBJECTS + 0x1D000, OBJECTS + 0x30000       # bgs_t with 18 clients, its animations
LOADING, LOADED = OBJECTS + 0x60000, OBJECTS + 0x60800  # loadAnim_t's, their number
COMMAND, HOLDRAND, VEHICLE = OBJECTS + 0x61000, OBJECTS + 0x61100, OBJECTS + 0x62000
CI = OBJECTS + 0x64000
NAMES = ("pb_stand_alert", "PB_Stand_Alert", "pb_run_fast", "pt_reload", "pb_crouch", "")


def string_hash(s):
    h = 0
    for i, c in enumerate(s.lower().encode()):
        h += c * (119 + i)
    return h


def game(s):
    s.w.u64(TLS_BLOCK + 0x28, BGS)
    s.w.u64(BGS, ANIMS)
    s.w.write(BGS + 0x20, i32(5000, 4950, 16, s.rnd.randrange(3)))


# an animation's number by its name

def index_setup(s):
    r = s.rnd
    game(s)
    names = [r.choice(NAMES) for _ in range(6)]
    n = r.randrange(7)
    s.w.write(ANIMS + 0x1E000, i32(n))
    for i, name in enumerate(names):
        s.w.write(ANIMS + 0x78 * i, name.encode() + b"\0")
        s.w.write(ANIMS + 0x78 * i + 0x58, i32(string_hash(name) + (r.random() < 0.2)))
    loading = r.random() < 0.5
    s.w.u64(va("t6s@bgame/bg_animation.cpp@@g_pLoadAnims"), LOADING if loading else 0)
    s.w.u64(va("t6s@bgame/bg_animation.cpp@@g_piNumLoadAnims"), LOADED)
    s.w.write(LOADED, i32(n))
    for i, name in enumerate(names):
        s.w.write(LOADING + 0x50 * i + 8, i32(string_hash(name) + (r.random() < 0.2)) + name.encode() + b"\0")


def find_anim(mu):
    m = STATE["m"]
    # not the instance: the original leaves RCX as it is, and 140504380 stores it only to reuse its place
    m.observed.append(("find", m.read_cstr(m._arg(mu, 1, "q")), m.read_cstr(m._arg(mu, 2, "q")), m._arg(mu, 3, "q"),
                       m._arg(mu, 4, "q") & 0xFFFFFFFF))
    m.program_write(m._arg(mu, 3, "q"), struct.pack("<Q", STATE["calls"].getrandbits(32)))
    return 0


# vehicles

VEHICLES = ("tank", "Heli_Gunner", "a_name_of_more_than_23_letters", "littlebird", "TANK", "\xe9lan", "")
TABLE = "t6s@bgame/bg_animation.cpp@@"


def vehicles_setup(s):
    """One branch is out of reach: I_strncpyz's for no name (140604AD7), after which the function reads the name."""
    r = s.rnd
    n = r.choice((0, 1, 3, 15, 16, r.randrange(17)))
    for i in range(18):
        used = i < n or (i == 16 and r.random() < 0.5)  # what follows the table when it is full
        text = s.w.cstr(r.choice(("tank", "other", "x%d" % i, "x%d" % i, "x%d" % i, "x%d" % i)))
        s.w.write(va(TABLE + "animVehicleNameStr") + 16 * i, struct.pack("<Qq", text if used else 0, 0 if used else -1))
    s.w.write(va(TABLE + "animVehicleTypes"), bytes([0x55]) * 0x44)
    s.w.write(va(TABLE + "animVehicleSeats"), bytes([0x55]) * 0x44)


# the state shown

def movement(s):
    game(s)
    s.w.u64(PM, PS)
    s.ints(PS + 0x1A0, (0, 7, 17))
    s.ints(PS + 0xC, (0, 0, 0x100, 0x100, 0xFFFFFEFF, -1))
    s.floats(PS + 0x34, 120, 120, 300)
    for i in (0, 7, 17):
        s.w.write(BGS + 0xD0 + 0x870 * i + 0x57C, i32(*(s.rnd.getrandbits(32) for _ in range(25))))
    s.number("player_runThreshhold", 110.0, 60.0, 0.0)
    s.number("player_moveThreshhold", 10.0, 50.0, 0.0)
    s.number("player_knockbackMoveThreshhold", 100.0, 30.0)


CLIENT_UPDATES = [0x14060EE20, 0x14060EFF0, 0x1400AE040, 0x14060F1A0, 0x14060F480, 0x14060F710, 0x14060F970, 0x14060FD60,
                  0x14060FEA0, 0x14060FF30, 0x14060FFE0, 0x1406100E0]
LOCAL_UPDATES = [0x14060ED60, 0x14060EF50, 0x14060EEB0, 0x14060F080, 0x14060F120, 0x14060F230, 0x14060F570, 0x14060F5E0,
                 0x14060F880, 0x14060FAF0, 0x14060FC90, 0x14060FE50, 0x14060FEE0, 0x14060FF80, 0x140610030, 0x1406101D0,
                 0x140610310, 0x140610390, 0x1406103D0, 0x1406104D0, 0x140610560, 0x1400AE040]


def update(address, nargs):
    def fake(mu):
        m = STATE["m"]
        m.observed.append((f"{address:X}", *(m._arg(mu, i, "q") for i in range(nargs))))
        return 0
    return fake


def player_setup(s):
    r = s.rnd
    game(s)
    s.ints(ES + 0x90, (0, 5, 0x405), (0, 9, 0x409))
    for lf in (CI + 0x460, CI + 0x4A0):
        s.w.write(lf, f32(1.0, 2.0, 3.0, 4.0) + i32(r.choice((0, 0x400, 5, 0x405, 77))) + b"\0" * 4
                  + struct.pack("<Q", ANIMS + 0x78 * 5) + i32(4000))
    s.ints(CI + 0x4F4, (0, 1, 1), (0, 5))
    s.w.u64(CI + 0x5E0, OBJECTS + 0x65000)
    for i in range(4):
        s.w.write(va("t6s@xanim/xanim.cpp@@g_xAnimInfo") + 0x50 * i + 0x34, f32(r.choice((0.0, -0.0, 0.0, 0.5, 1.0))))


def frame_rate(mu):
    m = STATE["m"]
    m.observed.append(("frame", m._arg(mu, 0, "q") & 0xFFFFFFFF, m._arg(mu, 1, "q"), m._arg(mu, 2, "q"),
                       m._arg(mu, 3, "q") & 0xFFFFFFFF, m._arg(mu, 4, "q"), floats(mu, m._arg(mu, 5, "q"), 3),
                       floats(mu, m._arg(mu, 6, "q"), 3)))
    return 0


def player_args(r):
    return [0, ES, CI, *(f32(*(r.uniform(-900, 900) for _ in range(3))) for _ in range(2))]


# an event

def event_setup(s):
    r = s.rnd
    game(s)
    s.w.u64(PM, PS)
    s.ints(PS + 0x4C, (100, 700, 333, 0, 1500), (100, 300, 2000, 0))
    s.w.write(COMMAND, struct.pack("<hhhhHH", 1, 2, r.randrange(4), r.randrange(4), 500, 600))
    for i in range(4):
        s.w.write(ANIMS + 0x78 * i + 0x48, f32(1.0))
        s.w.write(ANIMS + 0x78 * i + 0x54, i32(r.choice((500, 700, 1100, 200, 33, 0))))
        s.w.write(ANIMS + 0x78 * i + 0x5C, i32(r.choice((0, 0x1000, 0x4000, 0x4000, 0x8000, 0x8000, 0xC000, 0x3FFF))))
    s.w.write(HOLDRAND, i32(12345))


# a vehicle type

def vehicle_setup(s):
    r = s.rnd

    def text(at):
        s.w.u64(at, r.choice((0, s.w.cstr(""), s.w.cstr("name_%x" % (at & 0xFFF)), s.w.cstr("name_%x" % (at & 0xFFF)))))
    s.w.write(VEHICLE, bytes([0xCC]) * 0xDD8)
    for at in (0x2B8, 0x2C0, *range(0x590, 0x620, 0x10), 0x620, 0x630, *(0x7E8 + 0x18 * i for i in range(40)),
               *(0xBD8 + 0x20 * i for i in range(10))):
        text(VEHICLE + at)


def made_name(mu):
    """va("vehicle/%s", name)"""
    m = STATE["m"]
    text = m.read_cstr(m._arg(mu, 0, "q")).replace(b"%s", m.read_cstr(m._arg(mu, 1, "q")))
    m.program_write(VEHICLE + 0x1000, text + b"\0")
    return VEHICLE + 0x1000


def named(name, arg, result):
    def fake(mu):
        m = STATE["m"]
        at = m._arg(mu, arg, "q")
        m.observed.append((name, m.read_cstr(at) if at else None))
        return result(STATE["calls"])
    return fake


VEHICLE_FAKES = {"va": made_name, "SND_FindAliasId": named("sound", 0, lambda r: r.getrandbits(32)),
                 # its client and its last argument are not compared: the original sets neither register
                 "Key_StringToKeynum": named("key", 1, lambda r: r.randrange(256)),
                 "GraphFloat_Load": named("graph", 0, lambda r: r.getrandbits(40))}

CASES = [
    case("BG_AnimationIndexForString", "int", lambda r: [(r.choice(NAMES + ("pb_new", "x" * 70))).encode() + b"\0"], index_setup, 400,
         {"Scr_FindAnim": find_anim, "BG_AnimParseError": noted("error", "ss")}),
    case("BG_AddVehicleName", "void", lambda r: [r.choice(VEHICLES).encode("latin1") + b"\0", r.randrange(20), r.choice((0, 1, 2, -1)),
                                                 r.choice((0, 1, 4, 40, -1)), r.choice((0, 1, 6, 30, -1))], vehicles_setup, 400),
    case("BG_LocalEvalMoveStatus", "void", [PM], movement, 400),
    case("BG_PlayerAnimation", "void", player_args, player_setup, 300,
         {"BG_PlayerAngles": noted("angles", "iqq"), "BG_RunLerpFrameRate": frame_rate,
          "XAnimGetInfoIndex": noted("info", "qi", lambda r: r.randrange(4)), **{a: update(a, 2) for a in CLIENT_UPDATES}}),
    case("BG_AnimScriptEvent", "int", lambda r: [PM, r.randrange(37), r.randrange(2), r.randrange(2), HOLDRAND], event_setup, 500,
         {"BG_AnimScriptEventGetCommand": noted("command", "qiq", lambda r: COMMAND if r.random() < 0.9 else 0),
          "BG_ExecuteCommand": noted("execute", "qqiii", lambda r: r.randrange(-1, 900)), **{a: update(a, 1) for a in LOCAL_UPDATES}}),
    case("VehicleDef_PostLoadFixUp", "void", [VEHICLE], vehicle_setup, 60, VEHICLE_FAKES),
]
for c in CASES:
    c["imports"] = IMPORTS
