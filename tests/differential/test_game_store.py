"""The server game's smaller functions, Store build: its start and end, ranks, weapons, turrets, missiles, AI actors and
their nodes, links, and the menu files' preprocessor's tokens.

Inputs come from the original functions (auto.py): made-up entities, players, actors, sentients and nodes.
"""
import functools
import struct

import test_vehicle_commands as vehicles
from auto import POOL, auto as _auto
from harness import OBJECTS
from test_vehicle_commands import ENT, ENTITIES, LEVEL, contents, cycle, floats, stack, state
from test_vehicles_store import ATOF, ID, PLAYER, dvar
from unicorn import x86_const as X

auto = functools.partial(_auto, builds=["t6mp_msstore"])
ACTORS = OBJECTS + 0x70000    # level.actors, 0x3300 bytes each
ACTOR = ACTORS
SENTIENTS = 0x141ED8D50       # g_sentients
NODES = OBJECTS + 0xE0000     # the map's nodes, 0xB0 bytes each
WORLD = OBJECTS + 0xE4000     # GameWorldPath
SCRIPTS = OBJECTS + 0xE5000   # the species' animation scripts
CLIENTS = OBJECTS + 0x100000  # level.clients, 0x57F8 bytes each
SVS = OBJECTS + 0xF0000
TIME = LEVEL + 0x7D0


SETS_ENTITY = {"calls": {"setEnt@EntHandle": "v:qq"}}
SETS_SENTIENT = {"calls": {"setSentient@SentientHandle": "v:qq"}}


def called(name, args, fakes=None, observe=None, setup=stack, seeds=240, **more):
    case = auto(name, setup=setup, seeds=seeds, fakes=fakes or {}, observe=observe or {}, **more)
    for i, one in enumerate(case["inputs"]):
        one["args"] = args(i)
    return case


def actors(w, rnd):
    """32 actors, some near each other, their entities and sentients, and the nodes some of them have."""
    stack(w, rnd)
    w.u64(LEVEL + 0x50, ACTORS)
    w.u64(LEVEL + 0x48, SENTIENTS)
    w.u64(LEVEL + 8, ENTITIES)
    w.write(TIME, struct.pack("<I", 10000))
    w.u64(0x1424949D0, SCRIPTS)
    w.u64(0x1424949D8, SCRIPTS + 0x400)
    w.u64(WORLD + 0x10, NODES)
    here = None  # the first actor's place
    for i in range(32):
        entity, sentient, actor = ENTITIES + 0x368 * (20 + i), SENTIENTS + 0xA0 * i, ACTORS + 0x3300 * i
        w.write(entity, struct.pack("<i", 20 + i))
        x, y, z = (rnd.uniform(-60, 60) for _ in "xyz")
        w.write(entity + 0x134, struct.pack("<3f", x, y, z + rnd.choice((0, 0, 0, 300))))
        here = here or (x, y, z)
        w.u64(entity + 0x160, rnd.choice((0, actor)))
        w.u64(entity + 0x168, rnd.choice((0, sentient)))
        w.write(sentient, floats(rnd, 0x28))
        w.u64(sentient, entity)
        w.write(sentient + 8, struct.pack("<I", rnd.randrange(1, 4)))
        w.write(sentient + 0x3C, struct.pack("<HH", rnd.choice((0, 0, 21)), 3))
        w.write(sentient + 0x40, struct.pack("<HH", rnd.choice((0, 22, 23)), 3))
        node = NODES + 0xB0 * rnd.randrange(8)
        w.u64(sentient + 0x68, rnd.choice((0, node, node)))
        w.u64(sentient + 0x78, rnd.choice((0, node)))
        w.write(sentient + 0x94, struct.pack("<I", rnd.randrange(20000)))
        w.write(actor, struct.pack("<I", rnd.getrandbits(32) & ~1 | rnd.choice((0, 1, 1))))
        w.u64(actor + 8, entity)
        w.u64(actor + 0x10, sentient)
        w.write(actor + 0x1EE4, struct.pack("<i", rnd.choice((0x3FE, 20 + rnd.randrange(32)))))
        w.write(actor + 0x1DFC, struct.pack("<3f", *(rnd.choice((0.0, 0.5, -1.0, 40.0)) for _ in "xyz")))
    w.write(ACTOR + 0x18, struct.pack("<I", rnd.randrange(2)))
    w.write(ACTOR + 0x34, struct.pack("<6I", *(rnd.choice((100, 101)) for _ in range(6))))
    w.write(ACTOR + 0x4C, struct.pack("<III", rnd.randrange(3), 9000, rnd.choice((10000, 9999, 0))))
    w.write(ACTOR + 0xC0, struct.pack("<I", rnd.randrange(7)))
    for i in range(13):
        w.write(ACTOR + 0x58 + 8 * i, struct.pack("<II", rnd.randrange(4), rnd.randrange(12)))
    w.write(ACTOR + 0x1B4, bytes(rnd.randrange(256) for _ in range(4)))
    w.write(ACTOR + 0x34D, bytes((rnd.choice((0, 0, 0, 1)), rnd.choice((0, 1, 1, 1)))))
    w.write(ACTOR + 0x5CC, struct.pack("<H", rnd.choice((0, 77))))
    scripts = SCRIPTS + 0x400 * rnd.randrange(2)
    w.u64(ACTOR + 0x5D0, rnd.choice((0, scripts + 0x1B0, scripts)))
    w.u64(ACTOR + 0x5D8, 0x1111)
    w.write(ACTOR + 0x5FE, bytes((rnd.randrange(2), 0, rnd.randrange(2))))
    w.write(ACTOR + 0xA58, floats(rnd, 4))
    w.write(ACTOR + 0xA7C, struct.pack("<3f", *(x + rnd.uniform(-14, 14) for x in here)))
    w.write(ACTOR + 0xA94, struct.pack("<HH", rnd.choice((0, 0, 0, 25)), 4))
    w.write(ACTOR + 0xAA0, struct.pack("<I", rnd.choice((7999, 8000, 8001))))
    w.write(ACTOR + 0xB58, struct.pack("<IHH", 5, rnd.choice((0, 1, 9)), 6))
    w.write(ACTOR + 0xCAF, bytes((rnd.randrange(2),)))
    w.write(ACTOR + 0x1E28, struct.pack("<I", rnd.choice((0, 1, 1, 1))))
    for i in range(8):  # each node overlaps up to two others
        w.write(NODES + 0xB0 * i, floats(rnd, 0x2C))
        w.write(NODES + 0xB0 * i + 4, struct.pack("<I", rnd.choice((0, 0x40, 0x40, 0x41))))
        w.write(NODES + 0xB0 * i + 0x20, struct.pack("<3f", *(rnd.uniform(-14, 14) for _ in "xyz")))
        w.write(NODES + 0xB0 * i + 0x40, struct.pack("<hh", rnd.choice((-1, 1, 2)), rnd.choice((-1, 3, 4))))
        w.write(NODES + 0xB0 * i + 0x50, struct.pack("<HHi", rnd.choice((0, 1, 2)), 5, rnd.choice((0, 9999, 10000, 10001, 0x7FFFFFFF))))
        w.write(NODES + 0xB0 * i + 0x74, struct.pack("<4h", 1, rnd.choice((1, 1, 2)), 7, rnd.randrange(5)))
    w.u64(at_world(), WORLD)


def at_world():
    import symbols
    return symbols.resolve("t6mp_msstore", "?gameWorldCurrent@@3PEAUGameWorldPath@@EA")[0]


def goal(w, rnd):
    actors(w, rnd)
    w.write(ACTOR + 0xC40, struct.pack("<8f", *(rnd.uniform(-14, 14) for _ in range(6)), rnd.choice((5.0, 15.0, 40.0)), rnd.choice((5.0, 15.0, 40.0))))
    w.u64(ACTOR + 0xC68, rnd.choice((0, 0, ENT)))


SELF = lambda i: [("q", ACTOR)]
SENTIENT = lambda i: ("q", SENTIENTS + 0xA0 * (i % 5))
NODE = lambda i: ("q", NODES + 0xB0 * (i % 8))
CASES = [
    called("Actor_KeepClaimedNode", SELF, setup=goal, seeds=600),
    called("Actor_PreThink", SELF, setup=actors),
    called("Actor_CheckCollisions", SELF, setup=actors, seeds=400, **SETS_ENTITY),
    called("Actor_KillAnimScript", SELF, setup=actors, observe=ID),
    called("Actor_AnimMoveAway", lambda i: [("q", ACTOR), ("q", SCRIPTS + 0x18 * (i % 20))], setup=actors),
    called("Actor_AnimCombat", SELF, setup=actors),
    called("Actor_Exposed_NonCombat_Anim", SELF, setup=actors),
    called("Actor_SimplifyStateTransitions", SELF, setup=actors, seeds=400),
    called("Actor_GetPerfectInfo", lambda i: [("q", ACTOR), SENTIENT(i)], setup=actors),
    called("Sentient_ClaimNode", lambda i: [SENTIENT(i), NODE(i // 5) if i % 7 else ("q", 0)], setup=actors, seeds=400),
    called("Path_ClaimNode", lambda i: [NODE(i), SENTIENT(i // 8)], setup=actors, **SETS_SENTIENT),
]


def claimed(w, rnd):
    actors(w, rnd)
    for i in range(5):
        w.u64(SENTIENTS + 0xA0 * i + 0x68, NODES + 0xB0 * rnd.randrange(8))


def path(w, rnd):
    actors(w, rnd)
    at = POOL + 0x5000
    for i in range(4):
        w.write(at + 0x1C * i + 0x18, struct.pack("<i", rnd.randrange(8)))
    w.write(at + 0x380, struct.pack("<7h", rnd.choice((0, 1, 5, -1)), 4, 3, rnd.choice((0, 1, 2, 3, -1)), 9, 9, 9))
    w.write(at + 0x3F9, b"\1")


CASES += [
    called("Path_RelinquishNode", lambda i: [SENTIENT(i), (0, 5000, -1)[i % 3]], setup=claimed, observe=ID, **SETS_SENTIENT),
    called("Path_Clear", lambda i: [("q", POOL + 0x5000)], setup=path),
    called("G_GetNodeTypeFromClassname", lambda i: [(b"node_pathnode\0", b"node_balcony\0", b"node_negotiation_end\0", b"node_\0", b"\0",
                                                    b"node_cover_crouch\0", b"node_cover_crouch_window\0", b"node_pathnodes\0")[i % 8]], seeds=8,
           fakes={"Com_Error": lambda mu: None}),
]


# ---- the game's start and end, and its players
def players(w, rnd):
    stack(w, rnd)
    w.u64(LEVEL, CLIENTS)
    w.write(LEVEL + 0x80, struct.pack("<I", rnd.randrange(9)))
    w.write(LEVEL + 0x2D64, struct.pack("<I", rnd.choice((0, 0, 0, 1, 2, 3))))
    w.write(LEVEL + 0x3170, floats(rnd, 21))
    w.write(LEVEL + 0x325C, struct.pack("<I", rnd.choice((2, 12, 5))))
    for i in range(9):
        w.write(CLIENTS + 0x57F8 * i + 0x5428, struct.pack("<I", rnd.choice((0, 1, 2, 2, 2))))
        w.write(CLIENTS + 0x57F8 * i + 0x54F4, struct.pack("<I", rnd.choice((0, 1, 2, 9))))
        w.write(CLIENTS + 0x57F8 * i + 0x55C4, struct.pack("<11i", *(rnd.choice((0, 0, 1, 2, 5, -3)) for _ in range(11))))


def sort(m, mu):
    """qsort, with the one that comes later first when both runs' comparisons would say the same: by the client's number."""
    base, count = mu.reg_read(X.UC_X86_REG_RCX), mu.reg_read(X.UC_X86_REG_RDX)
    m.observed.append(("qsort", base, count, mu.reg_read(X.UC_X86_REG_R8)))
    if count:
        numbers = struct.unpack(f"<{count}i", bytes(mu.mem_read(base, 4 * count)))
        m.program_write(base, struct.pack(f"<{count}i", *sorted(numbers, key=lambda n: n * 7 % 5)))


def ranked(w, rnd):
    players(w, rnd)
    import symbols
    w.u64(symbols.resolve("t6mp_msstore", "?svs_clients@@3PEAEEA")[0], SVS)
    w.write(POOL + 0x5000, struct.pack("<2i", *(0, 0) if rnd.random() < 0.1 else (0, 1) if rnd.random() < 0.5 else (1, 0)))
    w.write(SVS, struct.pack("<I", rnd.choice((2, 5, 5, 5, 5, 5))))
    w.write(SVS + 0x4E380, struct.pack("<I", rnd.choice((2, 5, 5, 5, 5, 5))))


CASES += [
    called("GScr_ExitLevel", lambda i: [], setup=players),
    called("CalculateRanks", lambda i: [], setup=players, imports={"api-ms-win-crt-utility-l1-1-0.dll!qsort": (sort, 0)}),
    called("SortRanks", lambda i: [("q", POOL + 0x5000), ("q", POOL + 0x5004)], setup=ranked, seeds=900),
    called("G_ExitAfterConnectPaths", lambda i: [], setup=lambda w, rnd: (stack(w, rnd), dvar(w, rnd, 0x141D10160, (0, 1, 2, 3)))[0]),
    called("GScr_AddEntity", lambda i: [("q", (ENT, 0, ENTITIES)[i % 3])]),
]


def lifted(mu):
    """The dvar's value and its domain are on the caller's stack."""
    m = state["w"].m
    sp = mu.reg_read(X.UC_X86_REG_RSP)
    first = 1 if mu.reg_read(X.UC_X86_REG_RCX) == POOL + 0x100 else 0
    values = [struct.unpack("<Q", bytes(mu.mem_read(sp + 0x28 + 8 * i, 8)))[0] for i in range(3)]
    value, domain = (values[0], values[1]) if first else (mu.reg_read(X.UC_X86_REG_R9), values[0])
    m.observed.append(("dvar", first, m.read_cstr(mu.reg_read(X.UC_X86_REG_RDX if first else X.UC_X86_REG_RCX)),
                       bytes(mu.mem_read(value, 4)), bytes(mu.mem_read(domain, 8))))
    return POOL + 0x200


def variants(w, rnd):
    stack(w, rnd)
    w.write(0x14265D0AC, struct.pack("<I", rnd.choice((0, 1, 5, 5, 0xFFFFFFFF, 254, 255))))
    w.write(LEVEL + 0x1488, struct.pack("<I", 7))
    for i in range(256):
        at = OBJECTS + 0x100000 + 0x20 * i
        w.u64(0x14265D3B0 + 8 * i, at)
        w.write(at, struct.pack("<Qi", OBJECTS + 0x110000, rnd.choice((0, 0, 1, 7, -1, -3))))
    w.write(OBJECTS + 0x110000, b"a_weapon_mp\0")


CASES += [
    called("G_RegisterRegisterToolDvars", lambda i: [], fakes={
        "Dvar_FindMalleableVar": lambda mu: state["seed"] % 2 and POOL + 0x100, "Dvar_RegisterNew": lifted, "Dvar_Reregister": lifted},
        calls={"Dvar_RegisterNew": "q:siixxs", "Dvar_Reregister": "v:qsii"}, seeds=16),
    called("SaveRegisteredWeapons", lambda i: [], setup=variants, seeds=60),
    called("G_SetupWeaponDef", lambda i: [], seeds=40, setup=lambda w, rnd: (stack(w, rnd), w.write(0x14265D0AC, struct.pack("<I", rnd.choice((0, 0, 9)))),
                                                                          w.write(0x141D00520, floats(rnd, 256)))[0]),
    called("G_MeansOfDeathFromScriptParam", lambda i: [i % 4], setup=lambda w, rnd: (
        stack(w, rnd), w.write(0x141EF6B96, struct.pack("<21H", *range(0x101, 0x116))), w.write(0x1408F03E0, struct.pack("<21Q", *(0x141EF6B96 + 2 * i for i in range(21)))))[0],
        fakes={"Scr_GetConstString": lambda mu: 0x100 + state["seed"] % 24 if state["seed"] % 25 else 0}),
]


def missile(offsets):
    def setup(w, rnd):
        stack(w, rnd)
        w.write(ENT + 0x2A4, struct.pack("<I", rnd.randrange(3)))
        for i, va in enumerate(offsets):
            at = POOL + 0x3400 + 0x100 * i
            w.u64(va, rnd.choice((0, at, at, at, at)))
            kind = rnd.choice((2, 6, 8))
            w.write(at + 0x18, struct.pack("<I", kind))
            if kind == 2:
                w.write(at + 0x20, struct.pack("<f", 12.5 + i))
            elif kind == 6:
                w.write(at + 0x20, struct.pack("<i", 300 + i))
            else:
                w.u64(at + 0x20, w.cstr(f"7.25{i}"))
    return setup


def tag_axis(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<12f", *(1.5 * i - 4 for i in range(12))))


def axis_angles(mu):
    out = mu.reg_read(X.UC_X86_REG_RDX)
    m = state["w"].m
    m.observed.append(("axis", bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 36))))
    m.program_write(out, struct.pack("<3f", 5.0, 6.0, 7.0))


def rider(w, rnd):
    vehicles.vehicle(w, rnd)
    for n in range(3):
        w.u64(ENTITIES + 0x368 * n + 0x158, vehicles.CLIENT)
    w.write(vehicles.CLIENT + 0x56FA, bytes((rnd.randrange(2),)))
    w.write(vehicles.CLIENT + 0x488, floats(rnd, 3, 1, 9))


NAMES = [b"Player", b"  Two  spaces", b"^1Red^7Name", b"four    of them", b"     ", b"", b"^", b"^^", b"x" * 40, b"^1", b"a" * 31, b"a" * 30, b"a^", b" ^2 b"]


def spawned(w, rnd):
    stack(w, rnd)
    count = rnd.randrange(4)
    w.write(POOL + 0x3800 + 4, struct.pack("<i", count))
    for i in range(4):
        w.u64(POOL + 0x3808 + 16 * i, w.cstr(f"key{i}"))
        w.u64(POOL + 0x3810 + 16 * i, w.cstr(f"value{i}"))


CASES += [
    called("DroneClimbCeiling", lambda i: [("q", ENT)], setup=missile((0x141EDBA68, 0x141EDBC48)), imports=ATOF),
    called("JavelinClimbCeiling", lambda i: [("q", ENT)], setup=missile((0x141EDBB58, 0x141EDBAF8)), imports=ATOF),
    called("G_InitPlayerLinkAngles", lambda i: [PLAYER(i)], {
        "G_CalcTagParentAxis": tag_axis, "AxisToAngles": axis_angles, "G_UpdateViewAngleClamp": contents(X.UC_X86_REG_RDX)},
        {"G_CalcTagParentAxis": "qx", "AxisToAngles": "xx", "G_UpdateViewAngleClamp": "qx"}, setup=rider),
    called("ClientCleanName", lambda i: [NAMES[i % len(NAMES)] + b"\0" * 8, b"\xAA" * 40, 32], seeds=len(NAMES)),
    called("SP_turret", lambda i: [("q", ENT), ("q", POOL + 0x3800)], {"I_stricmp": cycle(0, 1, 1, 1), "Com_Error": lambda mu: None}, setup=spawned),
    called("GScr_GetFieldSetForEntityType", lambda i: [("q", ENT), ("q", POOL + 0x6000), ("q", POOL + 0x6008)], setup=lambda w, rnd: (
        stack(w, rnd), w.write(ENT + 0xD8, struct.pack("<h", rnd.randrange(-1, 22))), w.u64(ENT + 0x158, rnd.choice((0, vehicles.CLIENT))))[0]),
]


def centre(w, rnd):
    stack(w, rnd)
    w.write(ENT + 0x100, floats(rnd, 0x15))


def turned(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<9f", *(0.625 * i - 1.75 for i in range(9))))


CASES.append(called("G_EntityCentroid", lambda i: [("q", ENT), bytes(12)], {"AnglesToAxis": turned}, {"AnglesToAxis": "qx"}, setup=centre, seeds=40))

# ---- botlib/l_precomp.cpp
TOKENS = OBJECTS + 0x60000


def tokens(w, rnd):
    """A definition's parameters and tokens, each with GetMemory's word in front, now and then without."""
    stack(w, rnd)
    lists = []
    n = 0
    for _ in range(2):
        chain = [TOKENS + 0x500 * (n + k) + 0x10 for k in range(rnd.randrange(4))]
        n += len(chain)
        for this, following in zip(chain, chain[1:] + [0]):
            w.write(this - 4, struct.pack("<I", rnd.choice((0x12345678,) * 5 + (0,))))
            w.u64(this + 0x430, following)
        lists.append(chain[0] if chain else 0)
    w.write(POOL + 0x5000 - 4, struct.pack("<I", rnd.choice((0x12345678,) * 5 + (0,))))
    w.write(POOL + 0x5018, struct.pack("<QQ", *lists))
    # a source with a script being read
    w.u64(POOL + 0x6088, POOL + 0x7000)
    w.u64(POOL + 0x6090, rnd.choice((0, TOKENS)))
    w.u64(POOL + 0x7048, POOL + 0x7200 + rnd.randrange(50))
    w.write(POOL + 0x7074, struct.pack("<I", rnd.randrange(1000)))


def copied(mu):
    """PC_CopyToken: what the token on the caller's stack is made of; the rest was never set."""
    at = mu.reg_read(X.UC_X86_REG_RCX)
    state["w"].m.observed.append(("token", bytes(mu.mem_read(at, 2)), bytes(mu.mem_read(at + 0x400, 8)), bytes(mu.mem_read(at + 0x418, 24))))
    return TOKENS + 0x4000


def freed(m, mu):
    m.observed.append(("free", mu.reg_read(X.UC_X86_REG_RCX)))


CASES += [
    called("UnreadSignToken", lambda i: [("q", POOL + 0x6000)], {"PC_CopyToken": copied}, {"PC_CopyToken": "x"}, setup=tokens, seeds=40),
    called("PC_FreeDefine", lambda i: [("q", POOL + 0x5000)], setup=tokens, imports={"api-ms-win-crt-heap-l1-1-0.dll!free": (freed, 0)}),
]
