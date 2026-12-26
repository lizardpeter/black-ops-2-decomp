"""The rest of game/g_vehicle.cpp's seats, the nodes of the vehicles' paths (game/g_vehicle_path.cpp), the handles to
entities (game/enthandle.cpp), the physics library's vehicles (vehicle/nitrous_vehicle.cpp) and its lock, Store build.

Inputs come from the original functions (auto.py), around the made-up vehicle of test_vehicle_commands.py.
"""
import re
import struct

import test_vehicle_commands as vehicles
from auto import POOL, _image, auto as _auto
from harness import OBJECTS
from test_vehicle_commands import (CLIENT, ENT, ENTITIES, NITROUS, SCR_CONST, SERVER_VM, TYPE, VEHICLE, at_entity,
                                   called_on_vehicle, command, contents, cycle, floats, state, vehicle)
from unicorn import x86_const as X
import functools

auto = functools.partial(_auto, builds=["t6mp_msstore"])

SEAT_ENTRY = 0x14265A868
ID = {"Scr_NotifyId": "ixiii"}  # the client's number is not read, and the original leaves its register


def dvar(w, rnd, va, values, kinds=(1, 6, 7, 2, 8)):
    """A dvar at va: of a kind and value for Dvar_GetInt (or, for a bool, 1 and 8 of them), or none."""
    at = POOL + 0x3400
    w.u64(va, rnd.choice((0, at, at, at)))
    kind = rnd.choice(kinds)
    w.write(at + 0x18, struct.pack("<I", kind))
    v = rnd.choice(values)
    if kind == 1:
        w.write(at + 0x20, bytes([v != 0]))
    elif kind in (6, 7):
        w.write(at + 0x20, struct.pack("<i", v))
    elif kind == 2:
        w.write(at + 0x20, struct.pack("<f", v + 0.75))
    else:
        w.u64(at + 0x20, w.cstr(str(v)))


# ---- the physics library's lock
def threads(w, rnd):
    vehicles.stack(w, rnd)
    state["busy"] = rnd.randrange(3)
    w.u64(0x140A56780, POOL + 0x100)
    w.u32(0x14406FBF0, rnd.choice((5, 6, 7)))  # threadId: the main one's first


def try_enter(m, mu):
    state["busy"] -= 1
    record(b"try", mu)
    mu.reg_write(X.UC_X86_REG_RAX, int(state["busy"] < 0))


def record(what, mu):
    given = 0 if what == b"thread" else mu.reg_read(X.UC_X86_REG_RCX)
    state["w"].m.program_write(POOL + 0x1F000 + 16 * state["m"], struct.pack("<8sQ", what, given))
    state["m"] += 1


def section(what, result=None):
    def run(m, mu):
        record(what, mu)
        if result is not None:
            mu.reg_write(X.UC_X86_REG_RAX, result())
    return run


K = "kernel32.dll!"
LEAVE = {K + "LeaveCriticalSection": (section(b"leave"), 1), K + "GetCurrentThreadId": (section(b"thread", lambda: 5 + state["seed"] % 2), 0)}


# ---- game/g_vehicle.cpp
def weapons(w, rnd):
    for i in range(4):
        w.write(TYPE + 0x1C8 + 2 * i, struct.pack("<H", rnd.choice((3, 0x104, 5))))
    for i in range(8):
        w.u64(0x14265D3B0 + 8 * i, OBJECTS + 0x68000)
    w.u64(OBJECTS + 0x68010, OBJECTS + 0x69000)
    w.write(OBJECTS + 0x69ACC, floats(rnd, 4))


def linked(w, rnd):
    vehicle(w, rnd)
    weapons(w, rnd)
    w.write(CLIENT + 0x5700, floats(rnd, 16))
    w.write(TYPE + 0x19C, struct.pack("<I", rnd.randrange(2)))
    for n in range(3):
        w.u64(ENTITIES + 0x368 * n + 0x158, CLIENT)


def bodies(w, rnd):
    """The vehicle's body: one shape's broad phase entry, or a group of up to three."""
    vehicle(w, rnd)
    w.u64(VEHICLE + 0x778, NITROUS)
    data, entry = OBJECTS + 0x6A000, OBJECTS + 0x6B000
    w.u64(NITROUS, rnd.choice((0, data, data, data)))
    w.u64(data + 0xB0, entry)
    w.write(entry + 0x30, struct.pack("<I", rnd.choice((1, 2, 3))))
    count = rnd.randrange(4)
    for i in range(4):
        w.write(entry + 0x100 * i + 0x58, struct.pack("<II", rnd.getrandbits(32), rnd.getrandbits(32)))
        w.u64(entry + 0x100 * i + 0x38, entry + 0x100 * (i + 1) if i < count else 0)
    w.u64(entry + 0x60, entry + 0x100 if count else 0)


def seated(w, rnd):
    bodies(w, rnd)
    w.u64(VEHICLE + 0x778, rnd.choice((0, NITROUS, NITROUS)))
    w.write(TYPE + 0x28, struct.pack("<h", rnd.choice((4, 4, 0))))
    w.write(CLIENT + 0xFC, struct.pack("<I", rnd.choice((0x4000, 0x4000, 0x4000, 0x4000, 0x4100, 0x200, 0))))
    w.write(CLIENT + 0x478, struct.pack("<i", rnd.randrange(11)))
    w.write(CLIENT + 0x5534, b"a player\0")
    w.write(ENT + 8, struct.pack("<I", rnd.getrandbits(32)))
    w.write(ENT + 4, struct.pack("<I", rnd.getrandbits(32)))
    w.write(ENT + 0x14C, struct.pack("<HH", rnd.choice((0, 1, 2, 3)), rnd.randrange(100)))
    w.write(ENT + 0x1B4, struct.pack("<I", rnd.getrandbits(32)))
    for n in range(3):
        w.u64(ENTITIES + 0x368 * n + 0x158, CLIENT)
        w.write(ENTITIES + 0x368 * n + 0x14C, struct.pack("<HH", rnd.choice((7, 7, 7, 7, 7, 0)), 5))


def seat_order(w, rnd):
    vehicle(w, rnd)
    order = [rnd.randrange(-1, 11) for _ in range(11)] if rnd.random() < 0.7 else rnd.sample(range(11), 11)
    w.write(TYPE + 0xC4, struct.pack("<11i", *order))


def seats(w, rnd):
    vehicle(w, rnd)
    w.u64(ENT + 0x180, rnd.choice((0, VEHICLE, VEHICLE, VEHICLE, VEHICLE)))


def entering(w, rnd):
    vehicle(w, rnd)
    if rnd.random() < 0.05:
        w.u64(ENT + 0x180, 0)
    dvar(w, rnd, SEAT_ENTRY, (0, 0, 1, 1, 1, 2), (1, 1, 8))
    if rnd.random() < 0.5:
        w.u64(SEAT_ENTRY, POOL + 0x3400)
    w.write(ENT + 0x114, struct.pack("<f", rnd.choice((50.0, 2000.0, 2000.0, 2000.0, float("nan")))))
    w.write(VEHICLE + 0x718, struct.pack("<5i", *(rnd.choice((-1, 3, 4, 5)) for _ in range(5))))
    w.write(TYPE + 0xF4, floats(rnd, 5, 1, 400))
    w.u32(POOL + 0x1D000, 0xFFFF)
    x, y = rnd.uniform(-300, 300), rnd.uniform(-300, 300)
    state["points"] = [(x + rnd.uniform(-250, 250), y + rnd.uniform(-250, 250), 5.0) for _ in range(5)]
    for n in range(3):
        w.write(ENTITIES + 0x368 * n + 0x134, struct.pack("<2f", x, y))


def point(mu):
    state["n"] += 1
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<3f", *state["points"][state["n"] % 5]))


def box(w, rnd):
    vehicle(w, rnd)
    w.write(VEHICLE + 0x1BC + 0x44, struct.pack("<6f", *(rnd.choice((0.0, -0.0, float("nan"), 30.0, -30.0, rnd.uniform(-90, 90)))
                                                         for _ in range(6))))


PLAYER = lambda i: ("q", ENTITIES + 0x368 * (i % 3))
WEAPON_ARG = lambda i: (3, 0x104, 5, 0xFF000006)[i % 4]


def immune(w, rnd):
    vehicle(w, rnd)
    w.write(TYPE + 0xC, struct.pack("<7I", *(rnd.choice((0, 0, 1)) for _ in range(7))))
    w.write(TYPE + 0x28, struct.pack("<h", rnd.choice((4, 0, 6))))
    for i in range(8):
        w.u64(0x14265D3B0 + 8 * i, OBJECTS + 0x68000 + 0x20 * i)
        w.u64(OBJECTS + 0x68010 + 0x20 * i, OBJECTS + 0x69000 + 0x1000 * (i & 1))
    w.write(OBJECTS + 0x698D0, struct.pack("<I", 6))
    w.write(OBJECTS + 0x6A8D0, struct.pack("<I", 5))


CASES = [
    called_on_vehicle("VEH_IsOccupied", lambda i: [("q", ENT)], {"VEH_IsSeatOccupied": cycle(0, 0, 0, 1)}, setup=seats, seeds=300),
    called_on_vehicle("VEH_SetLinkAngleClamps", lambda i: [("q", TYPE), PLAYER(i), i % 11, ("q", POOL + 0x1E000)],
                      {"SetClientViewAngle": contents(X.UC_X86_REG_RDX)}, {"SetClientViewAngle": "qx"}, setup=linked),
    called_on_vehicle("VEH_SetPlayerVehicle", lambda i: [("q", ENT), i % 2], setup=bodies, imports=LEAVE),
    called_on_vehicle("VEH_UnlinkPlayer", lambda i: [PLAYER(i), i % 4, b"a reason\0"], {"VEH_IsOccupied": cycle(0, 1)},
                      setup=seated, seeds=400),
    called_on_vehicle("VEH_SwitchClientToSeat", lambda i: [("q", ENT), PLAYER(i), i % 4],
                      {"VEH_GetSeatPlayerOccupies": cycle(0, 3, 0xFFFFFFFF)}, {**ID, "VEH_UnlinkPlayer": "qis"}),
    called_on_vehicle("VEH_GetNextSeat", lambda i: [("q", TYPE), i % 12 - (i % 5 == 0)], setup=seat_order, seeds=400),
    called_on_vehicle("VEH_IsSeatOccupied", lambda i: [("q", ENT), i % 11], {"Com_Error": vehicles.failed}, setup=seats, seeds=500),
    called_on_vehicle("VEH_GetSeatToEnter", lambda i: [("q", ENT), PLAYER(i), 0, ("q", POOL + 0x1D000 if i % 7 else 0)],
                      {"G_DObjGetWorldBoneIndexPos": point, "VEH_IsSeatOccupied": cycle(0, 0, 1)},
                      {"G_DObjGetWorldBoneIndexPos": "qix"}, setup=entering, seeds=600),
    called_on_vehicle("VEH_GetRadius", lambda i: [("q", VEHICLE + 0x1BC)], setup=box),
    called_on_vehicle("VEH_IsImmune", lambda i: [("q", ENT), i % 23 - 1, i // 23 % 4, WEAPON_ARG(i // 3)], setup=immune, seeds=900),
]


# ---- game/g_vehicle_script_cmd.cpp
NAMES = [0x100 + i for i in range(6)]


def wheels(w, rnd):
    vehicle(w, rnd)
    w.write(SCR_CONST, bytes(0x600))
    w.write(0x141EF6D04, struct.pack("<6H", *NAMES))
    w.write(TYPE + 8, struct.pack("<h", rnd.choice((0, 0, 1, 2, 3, -1))))
    w.u64(TYPE, w.cstr("tank_mp"))
    w.write(VEHICLE + 0x280, struct.pack("<6i", *(rnd.choice((0, 1, 5, 31, 32, -1)) for _ in range(6))))


def driving(w, rnd):
    vehicle(w, rnd)
    w.write(VEHICLE + 0x138, struct.pack("<Ih", rnd.randrange(3), 7))
    w.write(TYPE + 8, struct.pack("<h", rnd.choice((2, 3, 4, 5, 6, 7))))
    w.write(NITROUS + 0x234, struct.pack("<f", rnd.choice((0.0, -1.0, 0.5))))
    w.u64(NITROUS + 0x290, rnd.choice((0, POOL + 0x4000)))


def node(mu):
    return (3 if state["seed"] % 5 else 0) << 16 | (0xFFFF if state["seed"] % 7 == 0 else state["seed"] % 5)


CASES += [
    command("CMD_VEH_GetWheelSurface", {"Scr_GetConstString": lambda mu: (NAMES + [0x55])[state["seed"] % 7]}, setup=wheels, seeds=500),
    command("CMD_VEH_DrivePath", {"Scr_GetEntityRef": node}, {**ID, "G_VehSetUpPathPos": "qh"}, setup=driving, seeds=500,
            calls={"destroy@phys_sys": "v:q"}),
]

# ---- game/g_vehicle_path.cpp
NODES, NODE_COUNT, FIELDS = 0x143E93170, 0x143E36754, 0x140A5D8F0
CONNECTPATHS = 0x141D10160
FIELD_NAMES = "targetname target target2 script_linkname script_noteworthy origin angles speed radius lookahead tension spawnflags".split()


def text(mu, register):
    got = state["w"].m.read_cstr(mu.reg_read(register))
    return got if isinstance(got, str) else got.decode("latin-1")


def field_table(w):
    """vn_fields as the original has it: what an auto case makes up for an array would move the fields' places."""
    image = _image("t6mp_msstore")
    w.write(FIELDS, image.mapped[FIELDS - image.base:FIELDS - image.base + 0x20 * 13])


def scan(mu):
    """sscanf of "%f %f %f": as many numbers as the text has."""
    numbers = text(mu, X.UC_X86_REG_RCX).split()
    sp = mu.reg_read(X.UC_X86_REG_RSP)
    out = [mu.reg_read(X.UC_X86_REG_R8), mu.reg_read(X.UC_X86_REG_R9),
           struct.unpack("<Q", bytes(mu.mem_read(sp + 0x28, 8)))[0]]
    for p, x in zip(out, numbers):
        mu.mem_write(p, struct.pack("<f", float(x)))
    return min(len(numbers), 3)


def same_name(mu):
    a, b = (text(mu, r).lower() for r in (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX))
    return (a > b) - (a < b) & 0xFFFFFFFF


def atof(m, mu):
    number = re.match(r"\s*[-+]?\d*\.?\d+", text(mu, X.UC_X86_REG_RCX))
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", float(number[0] if number else 0)))[0])


ATOF = {"api-ms-win-crt-convert-l1-1-0.dll!atof": (atof, 1)}


def path_nodes(w, rnd):
    vehicle(w, rnd)
    field_table(w)
    count = rnd.choice((0, 1, 3, 6))
    w.write(NODE_COUNT, struct.pack("<h", count))
    for i in range(6):
        w.write(NODES + 0x50 * i, struct.pack("<5Hhi", *(rnd.choice((0, 0x77, 0x77, 0x78)) for _ in range(5)), i, rnd.getrandbits(31)) +
                floats(rnd, 16))


def field(mu):
    return state["seed"] % 13 - 1 & 0xFFFFFFFF


def key_fields(w, rnd):
    path_nodes(w, rnd)
    # the scripts' field files: name, number, type
    w.u64(0x142483E00, POOL + 0x5000)
    entries = b"".join(name.encode() + b"\0" + struct.pack("<HB", number, kind) for name, number, kind in
                       (("script_text", 9, 2), ("script_float", 10, 6), ("script_int", 11, 7), ("script_none", 0, 2), ("script_vector", 12, 4)))
    w.write(POOL + 0x5000, (entries if rnd.random() < 0.8 else b"") + b"\0")
    # one field of each kind there is, over the table's last ones
    kinds = rnd.choice((None, 1, 2, 15, 4, 3))
    if kinds is not None:
        w.write(FIELDS + 0x20 * 11 + 0x14, struct.pack("<I", kinds))


KEYS = FIELD_NAMES + ["spawnflags"] * 8 + ["script_text", "script_float", "script_int", "script_none", "script_vector", "nothing", "TARGET"]


def spawn_vars(w, rnd):
    path_nodes(w, rnd)
    w.write(NODE_COUNT, struct.pack("<h", rnd.choice((0, 5, 5, 5, 5, 5, 5, 1999, 2000))))
    dvar(w, rnd, CONNECTPATHS, (0, 1, 2))
    count = rnd.randrange(4)
    w.write(POOL + 0x3800 + 4, struct.pack("<i", count))
    for i in range(4):
        w.u64(POOL + 0x3808 + 16 * i, w.cstr(f"key{i}"))
        w.u64(POOL + 0x3810 + 16 * i, w.cstr(f"value{i}"))
    state["fields"] = [struct.pack("<HIffff", rnd.choice((0, 0x70)), rnd.choice((0, 2, 4)),
                                   *(rnd.choice((-1.0, 0.0, -0.0, 12.5, float("nan"))) for _ in range(4))) for _ in range(4)]


def parsed(mu):
    """What a key sets: the name, the flags and the four numbers that have a flag of their own."""
    values = struct.unpack("<HIffff", state["fields"][state["m"] % 4])
    state["m"] += 1
    at = mu.reg_read(X.UC_X86_REG_R8)
    for off, x, f in ((0, values[0], "<H"), (0xC, values[1], "<I"), (0x10, values[2], "<f"), (0x14, values[3], "<f"), (0x30, values[4], "<f"),
                      (0x34, values[5], "<f")):
        state["w"].m.program_write(at + off, struct.pack(f, x))


def frames(w, rnd):
    vehicle(w, rnd)
    state["frames"], state["last"], state["ref"] = 0, rnd.choice((0, 1, 9)), 0


def refs(mu):
    state["ref"] += 1
    return (3 if state["seed"] % 5 else 1) << 16 | (4 if state["ref"] == 1 else 9)


def start_position(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RCX), struct.pack("<hhh", 4, 4, 0))


def next_position(mu):
    state["frames"] += 1
    end = state["frames"] > state["last"]
    over = end and not state["seed"] % 3 or state["frames"] > state["last"] + 3 and state["seed"] != 7  # one never gets there
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RCX), struct.pack("<hhh", 9 if end and state["seed"] % 3 and state["seed"] != 7 else 5, 4, over))
    return 0


# the path position is on the caller's stack: what the callees get of it is whether the pointers in it are none
CASES += [
    command("VP_ParseField", {"I_stricmp": same_name, "sscanf": scan}, {"sscanf": "ssxxx", "I_stricmp": "ss"}, setup=key_fields, seeds=700,
            args="sspb", strings=tuple(KEYS), imports=ATOF, calls={"sscanf": "i:ss"}),
    command("SP_info_vehicle_node", {"VP_ParseField": parsed}, setup=spawn_vars, seeds=500, args="pii"),
    command("GScr_GetVehicleNode", {"Scr_GetConstString": lambda mu: 0x77 if state["seed"] % 9 else 0, "Scr_GetOffset": field}, setup=path_nodes, seeds=400),
    command("GScr_GetVehicleNodeArray", {"Scr_GetConstString": lambda mu: 0x77 if state["seed"] % 9 else 0, "Scr_GetOffset": field}, setup=path_nodes, seeds=400),
    command("GScr_GetAllVehicleNodes", setup=path_nodes),
    command("GScr_GetTimeFromVehicleNodeToNode", {"Scr_GetEntityRef": refs, "G_VehSetUpPathPos": start_position, "G_VehUpdatePathPos": next_position},
            {"G_VehInitPathPos": "x", "G_VehSetUpPathPos": "xh", "G_VehUpdatePathPos": "x"}, setup=frames),
    command("GScr_SetVehicleNodeEnabled", {"Scr_GetEntityRef": node}, setup=path_nodes, seeds=400),
    command("GScr_CreateTrack", {"Scr_GetEntityRef": node}),
]
for case in CASES:
    if case["name"] == "VP_ParseField":
        for i, one in enumerate(case["inputs"]):  # a key and a value that is a text of its kind
            one["args"] = [KEYS[i % len(KEYS)].encode() + b"\0", (b"12.5 -3 700.25", b"7", b"-1.5 2", b"300")[i // 7 % 4] + b"\0",
                           ("q", NODES + 0x50 * (i % 6)), i // 5 % 4 != 0]
    if case["name"] == "SP_info_vehicle_node":
        for i, one in enumerate(case["inputs"]):
            one["args"] = [("q", POOL + 0x3800), i % 3 // 2, i % 5 // 3]


# ---- game/enthandle.cpp
HEAD, INFOS, LISTS, SENTIENT_LISTS, SENTIENTS = 0x143E1851C, 0x143E421B0, 0x143E419B0, 0x143E33F10, 0x141ED8D50
HANDLES = OBJECTS + 0x6C000


def rings(w, rnd):
    """Entities' and sentients' rings of handles in one array, and the free list after them."""
    vehicles.stack(w, rnd)
    entry = 1
    for lists, count in ((LISTS, 8), (SENTIENT_LISTS, 8)):
        for i in range(count):
            n = rnd.choice((0, 1, 2, 4))
            w.write(lists + 2 * i, struct.pack("<H", entry if n else 0))
            for k in range(n):
                handle = HANDLES + 4 * (entry + k)
                w.write(INFOS + 16 * (entry + k), struct.pack("<QHHI", handle, entry + (k + 1) % n, entry + (k - 1) % n, 0))
                w.write(handle, struct.pack("<HH", i + 1, entry + k))
            entry += n
    w.write(INFOS + 16 * entry, struct.pack("<QHHI", 0, entry + 1, 0, 0))
    w.write(INFOS + 16 * (entry + 1), struct.pack("<QHHI", 0, 0, 0, 0))
    w.write(HEAD, struct.pack("<I", rnd.choice((entry, entry, entry, entry, 0))))
    w.write(HANDLES, bytes(4))
    state["entry"] = entry


def handles(name, args, keep=("RemoveEntHandleInfo", "AddEntHandleInfo"), seeds=300):
    case = auto(name, setup=rings, seeds=seeds, keep=keep, fakes={"Com_Error": vehicles.failed})
    for i, one in enumerate(case["inputs"]):
        one["args"] = args(i)
    return case


CASES += [
    handles("EntHandleDissociateInternal", lambda i: [("q", (LISTS, SENTIENT_LISTS)[i % 2] + 2 * (i // 2 % 8))]),
    handles("RemoveEntHandleInfo", lambda i: [("q", (LISTS, SENTIENT_LISTS)[i % 2] + 2 * (i // 2 % 8)), i // 16 % 12]),
    handles("AddEntHandleInfo", lambda i: [("q", (LISTS, SENTIENT_LISTS)[i % 2] + 2 * (i // 2 % 8)), ("q", HANDLES)]),
    handles("setEnt@EntHandle", lambda i: [("q", HANDLES + 4 * (i % 12)), ("q", ENTITIES + 0x368 * (i // 12 % 8) if i % 5 else 0)], seeds=500),
    handles("setSentient@SentientHandle", lambda i: [("q", HANDLES + 4 * (i % 30)), ("q", SENTIENTS + 0xA0 * (i // 30 % 8) if i % 7 else 0)], seeds=500),
]


# ---- vehicle/nitrous_vehicle.cpp
WHEELS = OBJECTS + 0x6D000
TAGS = 0x141EF6CBC
JOINTS = 0x14449E980


def nitrous(w, rnd):
    bodies(w, rnd)
    data, body, path = OBJECTS + 0x6A000, OBJECTS + 0x6A800, OBJECTS + 0x6AA00
    w.write(NITROUS + 0x298, struct.pack("<I", rnd.getrandbits(32) & ~1 | rnd.choice((0, 0, 1))))
    w.write(NITROUS + 0x428, struct.pack("<iii", 0, 5, 1))
    w.write(NITROUS + 0x2D0, floats(rnd, 16))
    w.write(NITROUS + 0x240, struct.pack("<f", rnd.choice((0.0, 5.0, -5.0, -600.0, 600.0, float("nan")))))
    w.write(NITROUS + 0x3C4, struct.pack("<i", rnd.choice((0, 0, 2))))
    w.write(NITROUS + 0x400, struct.pack("<f", rnd.choice((-1.0, 0.0, 0.5, 1.0, float("nan")))))
    w.u64(NITROUS, data)
    w.u64(data, body)
    w.write(data + 0x30, floats(rnd, 32))
    w.write(data + 0xDC, struct.pack("<i", rnd.choice((0, 0, 1, -1))))
    w.write(body, floats(rnd, 0x70))
    w.write(body + 0x114, struct.pack("<i", rnd.choice((0, 0, 0, 1))))
    w.u64(NITROUS + 0x268, ENT)
    w.u64(NITROUS + 0x288, rnd.choice((0, path + 0x200)))
    w.u64(NITROUS + 0x290, rnd.choice((0, path)))
    w.u64(path + 0x70, path + 0x100)
    w.write(path + 0x200, floats(rnd, 16))
    for i in range(6):
        w.write(WHEELS + 0x100 * i, floats(rnd, 0x40))
        w.u64(NITROUS + 0x438 + 8 * i, rnd.choice((0, WHEELS + 0x100 * i, WHEELS + 0x100 * i)))
    parameter = NITROUS + 0x800
    w.write(parameter, floats(rnd, 0x42, 1, 500))
    w.write(parameter + 0xF8, struct.pack("<I", rnd.choice((0, 0, 1))))
    w.write(TYPE + 8, struct.pack("<h", rnd.choice((4, 0))))
    w.write(TYPE + 0x28, struct.pack("<h", rnd.choice((4, 0, 0))))


def righted(w, rnd):
    nitrous(w, rnd)
    w.u64(NITROUS + 0x288, OBJECTS + 0x6AC00)


def treads(w, rnd):
    nitrous(w, rnd)
    for i in range(6):
        w.u64(NITROUS + 0x438 + 8 * i, WHEELS + 0x100 * i)
    w.write(TAGS, struct.pack("<6H", *range(0x201, 0x207)))
    joints = (0x201, 0x205, 0x203, 0x202, 0x206, 0x204) if rnd.random() < 0.5 else (0,) * 6
    w.write(JOINTS, struct.pack("<6I", *joints))


def axis(mu):
    contents(X.UC_X86_REG_RCX)(mu)
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<9f", *(1.25 * i - 3 for i in range(9))))


def member(name, args, fakes=None, observe=None, setup=nitrous, seeds=300, **more):
    case = auto(name, setup=setup, seeds=seeds, fakes=fakes or {}, observe=observe or {}, **more)
    for i, one in enumerate(case["inputs"]):
        one["args"] = [("q", NITROUS), *args(i)]
    return case


CASES += [
    member("pause_physics@NitrousVehicle", lambda i: [i % 2], calls={"PhysPrint": "v:t"}),
    member("destructible_damage@NitrousVehicle", lambda i: [
        (b"left_tread_destroyed\0", b"right_tread_destroyed\0", b"left_tread\0", b"right_tread_destroyed2\0", 0, b"\0")[i % 6], i], setup=treads),
    member("?_update_orientation_constraint@NitrousVehicle@@QEAAXXZ", lambda i: [], setup=righted, seeds=900),
    member("start_path@NitrousVehicle", lambda i: [i % 3], {
        "AnglesToAxis": axis, "create_user_rigid_body@phys_sys": lambda mu: OBJECTS + 0x6F000,
        "create_rbc_custom_path@phys_sys": lambda mu: OBJECTS + 0x6F400}, {"AnglesToAxis": "xx"},
        calls={"set@user_rigid_body": "v:qq"}),
]



# ---- physics/phys_main.cpp
for name in ("Phys_EnterPhysicsCriticalSection", "Phys_LeavePhysicsCriticalSection"):
    CASES.append(auto(name, setup=threads, seeds=40, imports={
        K + "TryEnterCriticalSection": (try_enter, 1), K + "EnterCriticalSection": (section(b"enter"), 1),
        **LEAVE}))
