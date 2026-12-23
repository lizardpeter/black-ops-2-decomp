"""Vehicles' script commands (game/g_vehicle_script_cmd.cpp), their types and seats (game/g_vehicle.cpp) and the script
command that plays a sound and notifies, Store build.

Inputs come from the original functions (auto.py): a made-up vehicle with or without physics, its type, players, and
made-up results from the script argument functions they call.
"""
import functools
import struct

from auto import POOL, auto
from harness import OBJECTS
from store_globals import at
from unicorn import x86_const as X

auto = functools.partial(auto, builds=["t6mp_msstore"])

SERVER_VM = 0x142483EF0  # gScrVmPub[SCRIPTINSTANCE_SERVER]
SCR_CONST = 0x141EF6A00
ENTITIES = 0x141DEB320
LEVEL = 0x141D05980
VEHICLE_DEFS, VEHICLE_DEF_COUNT = 0x14265D0B0, 0x14265D0A8
VEHICLE = OBJECTS + 0x60000  # a vehicle_t
NITROUS = OBJECTS + 0x62000  # its NitrousVehicle
TYPE = OBJECTS + 0x64000     # its VehicleDef
CLIENT = OBJECTS + 0x66000   # the players' gclient_t
ENT = ENTITIES + 0x368 * 6
state = {}


def strings(w, rnd):
    w.u64(at(0x142275610), POOL)  # the string table: ids up to a few thousand stay in made-up memory


def stack(w, rnd):
    strings(w, rnd)
    w.write(SERVER_VM + 0x30, struct.pack("<I", rnd.randrange(5)))
    top = POOL + 0x3000
    w.u64(SERVER_VM + 0x20, top)
    w.u64(SERVER_VM + 0x08, top if rnd.random() < 0.1 else top + 0x100)
    w.write(top - 8, struct.pack("<I", rnd.choice((0, 6, 6))))
    state["w"], state["n"], state["m"], state["seed"] = w, 0, 0, rnd.randrange(10000)


def cycle(*values):
    """Results for each call in turn, the same in both runs."""
    def give(mu):
        state["n"] += 1
        return values[(state["n"] * 7 + state["seed"]) % len(values)]
    return give


def floats(rnd, n, low=-900, high=900):
    return struct.pack(f"<{n}f", *(rnd.uniform(low, high) for _ in range(n)))


def vehicle(w, rnd):
    stack(w, rnd)
    w.write(VEHICLE, floats(rnd, 0x7A0 // 4, -300, 300))
    w.write(VEHICLE, struct.pack("<h", rnd.choice((0, 3, -1))))
    w.write(VEHICLE + 0x138, struct.pack("<I", rnd.randrange(2)))
    w.write(VEHICLE + 0x2D8, struct.pack("<h", rnd.randrange(32)))
    w.write(VEHICLE + 0x2DC, struct.pack("<I", rnd.randrange(1 << 32)))
    w.write(VEHICLE + 0x2E8, struct.pack("<iI", rnd.choice((-1, 0, 1, 50)), rnd.randrange(4)))
    for i in range(4):
        w.write(VEHICLE + 0x36C + 0x24 * i, struct.pack("<I", rnd.randrange(3)))
        w.write(VEHICLE + 0x5A8 + 0x2C * i, struct.pack("<I", rnd.choice((0x3FF, 1, 2))))
    w.write(VEHICLE + 0x564, struct.pack("<f", rnd.choice((0.0, 1.5))))
    w.write(VEHICLE + 0x684, struct.pack("<20i", *(rnd.choice((-1, 0, 7, 12)) for _ in range(20))))
    w.write(VEHICLE + 0x730, struct.pack("<11I", *(rnd.choice((0x3FF, 0x3FE, 0, 1, 2)) for _ in range(11))))
    w.u64(VEHICLE + 0x778, rnd.choice((0, NITROUS, NITROUS)))
    w.u64(NITROUS + 0x220, NITROUS + 0x800)
    w.write(NITROUS + 0x800, floats(rnd, 1, 1, 900))
    w.u64(NITROUS + 0x278, TYPE)
    w.write(NITROUS + 0x298, struct.pack("<I", rnd.randrange(1 << 32)))
    w.write(TYPE, floats(rnd, 0xDD8 // 4, 1, 90))
    w.write(TYPE + 8, struct.pack("<h", rnd.choice((3, 6, 6, 1))))
    w.write(TYPE + 0xC, struct.pack("<I", rnd.choice((0, 0, 1))))
    w.write(TYPE + 0xB8, struct.pack("<3I", rnd.choice((0, 1, 1)), rnd.randrange(11), rnd.randrange(5)))
    w.write(TYPE + 0xF0, struct.pack("<i", rnd.choice((-1, 0, 1, 2))))
    w.u64(TYPE + 0x170, w.cstr("turret_mp"))
    for i in range(4):
        w.u64(TYPE + 0x1A8 + 8 * i, w.cstr(f"gunner_{i}_mp"))
    w.write(TYPE + 0x640, struct.pack("<I", rnd.randrange(2)))
    w.write(TYPE + 0x6B4, struct.pack("<I", rnd.choice((0, 1, 1))))
    w.write(VEHICLE_DEFS, struct.pack("<Q", TYPE) * 32)
    w.write(ENT, struct.pack("<I", 6))
    w.write(ENT + 0x5C, struct.pack("<8h", *(rnd.randrange(-32768, 32768) for _ in range(8))))
    w.write(ENT + 0x90, struct.pack("<H", rnd.randrange(1 << 16)))
    w.write(ENT + 0xE4, struct.pack("<I", rnd.choice((0, 0x100, 5, 6))))
    w.write(ENT + 0x134, floats(rnd, 6))
    w.u64(ENT + 0x180, VEHICLE)
    w.write(ENT + 0x190, bytes([rnd.choice((0x61, 0, 5, 0x5F))]))
    w.write(ENT + 0x1A4, struct.pack("<I", rnd.randrange(1 << 32)))
    w.write(ENT + 0x1C4, struct.pack("<i", rnd.choice((-5, 0, 1, 900))))
    for n in range(3):
        player = ENTITIES + 0x368 * n
        w.write(player, struct.pack("<I", n))
        w.write(player + 0xFB, bytes([rnd.randrange(2)]))
        w.write(player + 0x134, floats(rnd, 3))
        w.u64(player + 0x158, rnd.choice((0, CLIENT, CLIENT)))
        w.u64(player + 0x168, rnd.choice((0, POOL)))
    w.write(CLIENT + 0xFC, struct.pack("<I", rnd.choice((0, 0x4000))))
    w.write(0x143ED9A14, struct.pack("<I", rnd.choice((0, 4, 3))))  # sSessionModeState
    w.write(LEVEL + 0x78, struct.pack("<I", rnd.randrange(2)))


def vector(mu):
    n = mu.reg_read(X.UC_X86_REG_RDX)
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<3f", 10.75 + n * 400, -20.5, 1e3 * (n + 1)))


def at_entity(mu):
    """The entity's own place now and then: a direction without a length."""
    if state["seed"] % 5:
        return vector(mu)
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), bytes(mu.mem_read(ENT + 0x134, 12)))


def contents(*registers, result=None):
    """A fake that keeps the vectors it is given (on the caller's stack) where the two runs' memory is compared."""
    def run(mu):
        for r in registers:
            state["w"].m.program_write(POOL + 0x1F000 + 12 * state["m"], bytes(mu.mem_read(mu.reg_read(r), 12)))
            state["m"] += 1
        return result(mu) if result else None
    return run


def entity(mu):
    return (state["seed"] % 9 // 8) << 16 | state["seed"] % 3


def eye(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<3f", 1.5, 2.5, -3.5))


FAKES = {"CMD_VEH_GetVehicle": lambda mu: ENT, "Scr_GetVector": vector, "Scr_GetEntityRef": entity,
         "Scr_GetFloat": cycle(0.0, -1.0, 0.5, 1.0, 1.25, 60.0, float("nan")), "Scr_GetInt": cycle(0, 1, 2, 3, 0, 1, 2)}
OBSERVE = {"Scr_GetVector": "iix"}


def command(name, fakes=None, observe=None, setup=vehicle, **more):
    return auto(name, setup=setup, seeds=more.pop("seeds", 240), fakes={**FAKES, **(fakes or {})},
                observe={**OBSERVE, **(observe or {})}, **more)


GUNNER = {"Scr_GetInt": cycle(0, 1, 2, 3, 0, 1, 4, 0xFFFFFFFF)}
CASES = [command(name) for name in """
CMD_VEH_FreeVehicle CMD_VEH_ResumeSpeed CMD_VEH_UseVehicle CMD_VEH_SetDrivePathPhysicsScale CMD_VEH_SetMaxSpeed
CMD_VEH_IsTurretReady CMD_VEH_SetMaxPitchRoll CMD_VEH_SetYawSpeed CMD_VEH_IsVehicleImmuneToDamage
""".split()]
# Scr_NotifyId's second argument is not read, and the original leaves its register
for case in CASES:
    if "Scr_NotifyId" in case.get("observe", ()):
        case["observe"]["Scr_NotifyId"] = "ixiii"
CASES += [command(name, GUNNER) for name in """
CMD_VEH_SetGunnerTargetVec CMD_VEH_GetGunnerTargetEnt CMD_VEH_GetGunnerAnimPitch CMD_VEH_GetGunnerAnimYaw
CMD_VEH_FireGunnerWeapon
""".split()]
CASES += [
    command("CMD_VEH_SetGunnerTargetEnt", {**GUNNER, "Sentient_GetEyePosition": eye, "G_EntityCentroid": eye},
            {"Sentient_GetEyePosition": "qx", "G_EntityCentroid": "qx"}),
    command("CMD_VEH_ResetViewClamp", {"VEH_GetSeatPlayerOccupies": cycle(0, 3, 0xFFFFFFFF)}),
    command("CMD_VEH_StartPath", calls={"start_path@NitrousVehicle": "v:qi"}),
    # 14032C221: an entity of the table whose address is null
    command("CMD_VEH_SetLookAtEnt", calls={"setEnt@EntHandle": "v:qq"}),
    # 14032DF67 and 14032DF9F: without a vehicle, which CMD_VEH_GetVehicle has just made sure of, it crashes after them
    command("CMD_VEH_SetSeatOccupied", {"Scr_GetInt": cycle(0, 1, 2, 3, 0, 1, 10, 0)}, seeds=400),
    command("CMD_VEH_JoltBody", {"Scr_GetVector": at_entity, "VEH_JoltBody": contents(X.UC_X86_REG_RDX)},
            {"VEH_JoltBody": "qxffi"}),
]


def precache(w, rnd):
    vehicle(w, rnd)
    state["index"] = rnd.choice((0, 5, 31, 0xFFFFFFFF))


CASES.append(command("GScr_PrecacheVehicle", {"VEH_GetDefFromName": lambda mu: state["index"]}, setup=precache))


def called_on_vehicle(name, args, fakes=None, observe=None, setup=vehicle, **more):
    case = command(name, fakes, observe, setup, **more)
    for i, one in enumerate(case["inputs"]):
        one["args"] = args(i)
    return case


def get_vehicle(w, rnd):
    vehicle(w, rnd)
    w.write(SCR_CONST + 0x1DC, struct.pack("<H", 0x55))  # script_vehicle
    for n in range(4):
        w.write(ENTITIES + 0x368 * n + 0x192, struct.pack("<H", rnd.choice((0x55, 0x55, 0x54))))
        w.u64(ENTITIES + 0x368 * n + 0x180, rnd.choice((0, VEHICLE)))


CASES.append(auto("CMD_VEH_GetVehicle", setup=get_vehicle, seeds=160))
CASES.append(called_on_vehicle("CMD_VEH_Script_SetSpeed", lambda i: [("q", ENT)]))


def firing():
    def matrix(mu):
        mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<12f", *(1.5 * i - 4 for i in range(12))))

    def angles(mu):
        out = mu.reg_read(X.UC_X86_REG_RDX)
        contents(X.UC_X86_REG_RCX)(mu)
        state["w"].m.program_write(out, struct.pack("<3f", 5.0, 6.0, 7.0))
    return called_on_vehicle(
        "VEH_GetSeatFiringOriginAngles", lambda i: [("q", ENT), i % 6, ("q", POOL + 0x1E000), ("q", POOL + 0x1E010)],
        {"G_DObjGetWorldBoneIndexMatrix": matrix, "vectoangles": angles,
         "BG_GetWeaponForFullName": cycle(0, 0x100, 5, 6, 7)},
        {"G_DObjGetWorldBoneIndexMatrix": "qix", "vectoangles": "xq"})


CASES.append(firing())


def avoidance(w, rnd):
    vehicle(w, rnd)
    for i in range(96):
        w.write(0x141CD9F20 + 0x34 * i + 0x2C, struct.pack("<I", rnd.choice((0x3FF, 6, 6))))
    w.write(0x141CD9F10, struct.pack("<I", 9))


CASES.append(command("CMD_VEH_SetVehicleAvoidance", {
    "VEH_GetRadius": cycle(3.0, 15.0, 80.5, float("nan")), "Avoid_Allocate": contents(
        X.UC_X86_REG_RDX, result=cycle(0x61, 0, 4))},
    # the time, 2 seconds, is compiled into the Store's: the original doesn't pass it
    {"Avoid_Allocate": "ixfxib"}, setup=avoidance, seeds=600))


# game/g_vehicle.cpp
def jolted(i):
    return [("q", ENT), ("q", POOL + 0x3800), ("f", (0.0, 0.5, 2.0)[i % 3]), ("f", i % 7 / 6), ("f", 17.6 * i)]


def jolt(w, rnd):
    vehicle(w, rnd)
    w.write(TYPE + 0x640, struct.pack("<I", rnd.choice((0, 0, 1))))
    w.write(POOL + 0x3800, rnd.choice((bytes(12), floats(rnd, 3, -1, 1))))
    w.write(TYPE + 0x6BC, struct.pack("<ff", rnd.uniform(0, 5), rnd.uniform(0, 3)))
    w.write(VEHICLE + 0x65C, floats(rnd, 1, 0, 5))


CASES.append(called_on_vehicle("VEH_JoltBody", jolted, setup=jolt, keep=("AnglesToAxis", "libm_sse2_sincosf_")))
CASES.append(called_on_vehicle("VEH_GetSeatPlayerOccupies", lambda i: [("q", ENT), ("q", ENTITIES + 0x368 * (i % 3))],
                               seeds=600, fakes={}, setup=lambda w, rnd: (
                                   vehicle(w, rnd), w.u64(ENT + 0x180, rnd.choice((0, VEHICLE, VEHICLE, VEHICLE)))) and None))


def next_seat(w, rnd):
    vehicle(w, rnd)
    w.u64(ENTITIES + 0x158, CLIENT)
    w.write(CLIENT + 0x474, struct.pack("<h", rnd.choice((6, 6, 6, 6, 0x3FF))))
    w.u64(ENT + 0x180, rnd.choice((0, VEHICLE, VEHICLE, VEHICLE, VEHICLE)))
    w.write(LEVEL + 0x7D0, struct.pack("<I", 10000))
    w.write(CLIENT + 0x56D8, struct.pack("<I", rnd.choice((9000, 9500, 9501, 0))))
    dvar = POOL + 0x3400
    w.u64(0x141DE1558, rnd.choice((0, dvar, dvar, dvar)))
    kind = rnd.choice((2, 2, 6, 7))
    w.write(dvar + 0x18, struct.pack("<I", kind))
    if kind == 2:
        w.write(dvar + 0x20, struct.pack("<f", 0.5))
    elif kind == 6:
        w.write(dvar + 0x20, struct.pack("<I", 1))
    else:
        w.u64(dvar + 0x20, w.cstr("0.5"))
    state["seat"] = rnd.choice((0, 1, 5, 10))
    state["order"] = [rnd.randrange(-1, 11) for _ in range(5)] + [state["seat"]]


def another_seat(mu):
    state["n"] += 1
    return state["order"][min(state["n"] - 1, 5)] & 0xFFFFFFFF


CASES.append(called_on_vehicle(
    "VEH_SwitchClientToNextSeat", lambda i: [("q", ENT), ("q", ENTITIES)],
    {"VEH_GetSeatPlayerOccupies": lambda mu: state["seat"], "VEH_GetNextSeat": another_seat,
     "VEH_IsSeatOccupied": lambda mu: state["order"][0] & 1}, setup=next_seat, seeds=600,
    imports={"api-ms-win-crt-convert-l1-1-0.dll!atof": (
        lambda m, mu: mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", float(
            m.read_cstr(mu.reg_read(X.UC_X86_REG_RCX)))))[0]), 1)}))


def boarding(w, rnd):
    vehicle(w, rnd)
    w.write(CLIENT + 0xFC, struct.pack("<I", rnd.choice((0, 0, 0, 0x4000))))
    w.write(CLIENT + 0x54F4, struct.pack("<I", 1))


CASES.append(called_on_vehicle(
    "Scr_Vehicle_Use", lambda i: [("q", ENT), ("q", ENTITIES + 0x368 * (i % 3)), ("q", ENTITIES)],
    {"VEH_GetOccupantsTeam": cycle(0, 1, 2), "VEH_GetSeatToEnter": cycle(0, 2, 0, 0xFFFFFFFF)},
    # that no script asks for the seat is compiled into the Store's VEH_GetSeatToEnter; the entry point goes unused
    {"VEH_GetSeatToEnter": "qqxx", "Scr_NotifyId": "ixiii"}, setup=boarding))


def spawn(w, rnd):
    stack(w, rnd)
    count = rnd.randrange(5)
    w.write(POOL + 0x3800 + 4, struct.pack("<i", rnd.choice((count, count, -1))))
    for i in range(count):
        w.u64(POOL + 0x3808 + 16 * i, w.cstr(f"key{i}"))
        w.u64(POOL + 0x3810 + 16 * i, w.cstr(f"value{i}"))


CASES.append(called_on_vehicle("SP_script_vehicle", lambda i: [("q", ENT), ("q", POOL + 0x3800 if i % 8 else 0)],
                               {"I_stricmp": cycle(0, 1, 1, 0xFFFFFFFF)}, setup=spawn, seeds=120))


def types(w, rnd):
    vehicle(w, rnd)
    w.write(LEVEL + 0x78, struct.pack("<I", rnd.choice((0, 1, 1))))
    count = rnd.choice((0, 1, 2, 4))
    w.write(VEHICLE_DEF_COUNT, struct.pack("<i", count))
    names = [None, "tank_mp", "defaultvehicle_mp", "DefaultVehicle_MP", "defaultvehicle_mq", "Quad", "defaultvehicle"]
    for i in range(count):
        w.u64(VEHICLE_DEFS + 8 * i, POOL + 0x3800 + 0x10 * i)
        name = rnd.choice(names)
        w.u64(POOL + 0x3800 + 0x10 * i, w.cstr(name) if name else 0)


def failed(mu):
    mu.reg_write(X.UC_X86_REG_RAX, 0)
    state["w"].m.end_call()


CASES += [
    auto("VEH_GetDefFromName", setup=types, seeds=600, strings=(None, "", "quad", "tank_mp", "heli"), fakes={
        "I_stricmp": cycle(0, 1, 1, 1, 1, 1), "G_LoadVehicle": cycle(0xFFFFFFFF, 0xFFFFFFFF, 3), "Com_Error": failed}),
    auto("G_LoadVehicle", setup=types, seeds=120, strings=("quad", "heli"), fakes={
        "VehicleDef_Register": lambda mu: TYPE, "BG_GetWeaponForFullName": cycle(0, 0x105, 7, 0x1FF)}),
]


# game_mp/g_scr_main_mp.cpp
CASES.append(auto("ScrCmd_PlaySoundWithNotify", setup=vehicle, seeds=240, fakes={
    "GetEntity": lambda mu: [ENT, ENT, 0][state["seed"] % 3], "SND_FindAliasId": cycle(0, 77, 78),
    "G_TempEntity": lambda mu: ENTITIES + 0x368 * 9}))
