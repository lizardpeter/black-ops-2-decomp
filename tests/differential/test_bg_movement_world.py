"""What the players' movement finds and keeps around it (Store MP): bg_mantle.cpp's check and dvars, bg_mover.cpp's
RestoreMovers, and bg_slidemove.cpp's gjkcc_prolog and gjkcc_epilog with their database.

The database is a small tree of nodes built here, its locks free or taken; the caches hold 0 to 5 pairs, each used since
the last time or not. What builds, fills and frees is faked and noted.
"""
import struct

import store_globals
from harness import OBJECTS
from test_bg_movement import PM, PML, PS, STATE, case, f32, floats, i32, noted, va

CG, CENTS = OBJECTS + 0x20000, OBJECTS + 0xB0000
INPUT, ORIGIN, INFO, NODES = OBJECTS + 0x1C000, OBJECTS + 0x1C100, OBJECTS + 0x1D000, OBJECTS + 0x1C400
PAIRS, PROXIMITY = OBJECTS + 0x1E800, OBJECTS + 0x1F800


def register(kind):
    """_Dvar_Register*: notes the texts and values; each dvar is an address of its own."""
    def fake(mu):
        m = STATE["m"]
        name = m.read_cstr(m._arg(mu, 0, "q"))
        if kind == "bool":
            rest = (m._arg(mu, 1, "q") & 0xFF, m._arg(mu, 2, "q") & 0xFFFFFFFF, m.read_cstr(m._arg(mu, 3, "q")))
        else:
            rest = (*(m._arg(mu, i, "f") & 0xFFFFFFFF for i in (1, 2, 3)), m._arg(mu, 4, "q") & 0xFFFFFFFF,
                    m.read_cstr(m._arg(mu, 5, "q")))
        m.observed.append((kind, name, *rest))
        return OBJECTS + 0x10 * len(m.observed)
    return fake


def heights(s):
    s.w.write(va("t6s@bgame/bg_mantle.cpp@@s_mantleTrans") + 8, f32(s.rnd.choice((57.0, 64.5))))


# Mantle_Check

def mantle_setup(s):
    r = s.rnd
    s.w.u64(PM, PS)
    s.ints(PS + 4, (0, 0, 0, 0, 1, 9, 10, 11))
    s.ints(PS + 0xC, (0, 0, 0, 0, 4, 0xFFFFFFFB))
    s.floats(PS + 0x28, 4000, 4000, 900)
    s.w.write(PS + 0x70, bytes([1]))
    s.ints(PS + 0xFC, (0, 0, 0, 0, 4, 8, 8, 0xC, 0xFFFFFFF3))
    s.ints(PS + 0x51C, (0, -1, 0x190, r.getrandbits(31)))
    s.flag("mantle_debug", 0.3)
    s.flag("mantle_enable", 0.95)
    s.flag("prone_bipod_enable", 0.7)


def surface(mu):
    m, r = STATE["m"], STATE["calls"]
    trace, direction = m._arg(mu, 2, "q"), m._arg(mu, 3, "q")
    m.observed.append(("surface", m._arg(mu, 0, "q"), m._arg(mu, 1, "q"), floats(mu, trace, 4)))
    mu.mem_write(trace + 0x14, i32(r.choice((0, 0x4000000, 0x8000000, 0xC000000)) | r.choice((0, 0x10000000)) | r.getrandbits(20)))
    mu.mem_write(direction, f32(*(r.uniform(-1, 1) for _ in range(3))))
    return r.random() < 0.85


def ledge(mu):
    m, r = STATE["m"], STATE["calls"]
    results = m._arg(mu, 2, "q")
    # not the second argument: the original doesn't set it for the second and third calls, and 140619CE0 never reads it
    m.observed.append(("ledge", m._arg(mu, 0, "q"), bytes(mu.mem_read(results, 0x3C)), m._arg(mu, 3, "f") & 0xFFFFFFFF))
    mu.mem_write(results + 0x18, f32(r.random()))  # what one height finds stays for the next
    return r.random() < 0.4


# RestoreMovers

def movers_setup(s):
    r = s.rnd
    s.w.write(OBJECTS + 0x100, b"\0")
    n = r.choice((0, 1, 5, 64, -1))
    s.w.write(va("?sv_moversCount@@3HA"), i32(n))
    s.w.write(va("?sv_movers@@3PAHA"), i32(*(r.randrange(40) for _ in range(64))))
    for i in range(40):
        s.w.write(va("?g_entities@@3PAUgentity_t@@A") + 0x368 * i + 0xFB, bytes([r.random() < 0.7]))
    for name in ("sv_movers_origin", "sv_movers_angles", "cl_movers_origin", "cl_movers_angles"):
        s.w.write(va(f"?{name}_backup@@3PATvec3_t@@A"), f32(*(r.uniform(-900, 900) for _ in range(192))))
    s.w.u64(store_globals.at(0x140E53A20), CG)
    s.w.u64(store_globals.at(0x140E4F8E0), CENTS)
    s.w.write(CG + 0x882B4, i32(*(r.randrange(40) for _ in range(64)), r.choice((0, 1, 5, 64, -1))))


def leaves_the_loop(mu):
    """Com_Error drops the frame: both runs end here."""
    STATE["m"].observed.append(("error",))
    STATE["m"].end_call()


# the gjkcc database

DATABASES = ("?g_gjkcc_info_client_database@@3Ugjkcc_info_database_t@@A", "?g_gjkcc_info_server_database@@3Ugjkcc_info_database_t@@A")
SHAPES = (  # a tree's nodes: key, left, right
    [(500, 1, 2), (300, 3, None), (800, None, 4), (100, None, None), (900, None, None)],
    [(500, None, None)],
    [],
)


def database_setup(s, missing):
    r = s.rnd
    keys = []
    for d, name in enumerate(DATABASES):
        shape = r.choice(SHAPES if missing else SHAPES[:2])
        base = NODES + 0x200 * d
        for i, (key, left, right) in enumerate(shape):
            s.w.write(base + 0x40 * i, struct.pack("<QIIQQi", INFO + 0x300 * i, key, 0, *(base + 0x40 * n if n is not None else 0
                                                                                        for n in (left, right)), 0))
        s.w.write(va(name), struct.pack("<QiiB", base if shape else 0, r.choice((0, 0, 0, 1)), 7, d))
        keys.append([k for k, _, _ in shape])
    server = r.randrange(2)
    ids = keys[server] + ([1, 400, 600, 1000] if missing else [])
    s.w.write(INPUT, struct.pack("<IB3xQi", r.choice(ids), server, PROXIMITY, r.choice((0x3818813, 1))))
    for i in range(6):  # the last is what a new one is
        at = INFO + 0x300 * i
        s.w.write(at, bytes([0x33]) * 0x250)
        s.w.write(at + 0x78, i32(5))
        s.w.write(at + 0x130, struct.pack("<QQQI", *(r.getrandbits(40) for _ in range(3)), r.getrandbits(16)))
        # m_allocator_state's padding, which nothing reads: the original copies there what its stack held, the harness's fill
        s.w.write(at + 0x174, b"\xCC" * 4)
        for vec in (0x110, 0x1B0, 0x1C0, 0x1E0, 0x1F0, 0x200):
            s.w.write(at + vec, f32(*(r.uniform(-900, 900) for _ in range(4))))
        s.w.write(at + 0x210, i32(r.choice((0, 0x820011, 1, -1)), r.randrange(8)))
        s.w.write(at + 0x230, i32(r.choice((0, 0, 1))))
        pairs = [PAIRS + 0x500 * (i % 3) + 0xA0 * n for n in range(r.randrange(6))] if i < 3 else []
        s.w.u64(at + 0x90, pairs[0] if pairs else 0)
        for n, pair in enumerate(pairs):
            s.w.write(pair + 0x74, i32(r.getrandbits(20), r.getrandbits(20), r.choice((0, 1, 1, 6, 7))))
            s.w.u64(pair + 0x98, pairs[n + 1] if n + 1 < len(pairs) else 0)
    s.w.write(ORIGIN, f32(r.uniform(-4000, 4000), r.uniform(-4000, 4000), r.uniform(-900, 900)))


def created(mu):
    m = STATE["m"]
    m.observed.append(("create", m._arg(mu, 1, "q"), m._arg(mu, 2, "q") & 0xFF, floats(mu, m._arg(mu, 3, "q"), 3)))
    return INFO + 0x300 * 5


def added(mu):
    m = STATE["m"]
    m.observed.append(("add", m._arg(mu, 0, "q"), m._arg(mu, 1, "q"), m._arg(mu, 2, "q") & 0xFFFFFFFF))
    m.program_write(NODES + 0x500, struct.pack("<Q", m._arg(mu, 1, "q")))
    return NODES + 0x500


def resized(mu):
    m = STATE["m"]
    this = m._arg(mu, 0, "q")
    m.observed.append(("resize", this, m._arg(mu, 1, "q") & 0xFF, m._arg(mu, 2, "q"), m._arg(mu, 3, "q") & 0xFFFFFFFF,
                       bytes(mu.mem_read(this + 0x110, 0x28))))
    return 0


def removed(mu):
    m = STATE["m"]
    m.observed.append(("remove", m._arg(mu, 0, "q"), m._arg(mu, 1, "q"), bytes(mu.mem_read(m._arg(mu, 1, "q"), 8))))
    return 0


def freed(mu):
    m = STATE["m"]
    at = m._arg(mu, 0, "q")
    m.observed.append(("free", at, *(m._arg(mu, i, "q") & 0xFFFFFFFF for i in (1, 2))))
    m.program_write(at, bytes([0xDD]) * 0xA0)  # nothing may read it again
    return 0


def cache_reset(mu):
    m = STATE["m"]
    this = m._arg(mu, 0, "q")
    m.observed.append(("reset", this, bytes(mu.mem_read(this + 0x150, 0x20))))
    m.program_write(this + 0x98, struct.pack("<Q", 0x1234))  # before the allocator's state is kept
    return 0


CASES = [
    case("Mantle_RegisterDvars", "void", [], heights, 4,
         {"_Dvar_RegisterBool": register("bool"), "_Dvar_RegisterFloat": register("float")}),
    case("Mantle_Check", "void", [PM, PML], mantle_setup, 900,
         {"Hatch_Check": noted("hatch", "qq", lambda r: r.random() < 0.1), "Mantle_FindMantleSurface": surface,
          # nor Mount_CheckProne's second: 1406193F0 never reads it, and the original leaves RDX as it is
          "Mantle_CheckLedge": ledge, "Mount_CheckProne": noted("prone", "q")}),
    case("RestoreMovers", "void", lambda r: [r.choice((0, 1, 1, 2)), 0, r.randrange(2)], movers_setup, 200,
         {"va": noted("va", "si"), "SV_LinkEntity": noted("server link", "q"), "CG_LinkEntity": noted("client link", "ii"),
          "Com_IsDedicatedServer": noted("dedicated", "", lambda r: r.random() < 0.02), "Com_Error": leaves_the_loop}),
    case("gjkcc_info_find", "uint64", lambda r: None, lambda s: None, 0),
    case("gjkcc_prolog", "void", [INPUT, ORIGIN], lambda s: database_setup(s, True), 500,
         {"create_gjkcc_info": created, "generic_avl_map_add": added, "cached_query_resize@gjk_query_output": resized}),
    case("gjkcc_epilog", "void", [INPUT, ORIGIN], lambda s: database_setup(s, False), 400,
         {0x140635040: removed, "PMM_FREE": freed, "reset_cache@gjk_query_output": cache_reset}),
]
KEYS = (500, 300, 800, 100, 900)


def find_inputs():
    """The keys that are there: any other makes the original read a null node."""
    out = []
    for server in (0, 1):
        for key in KEYS:
            for locked in (0, 1):
                def setup(w, server=server, locked=locked):
                    for i, (k, left, right) in enumerate(SHAPES[0]):
                        w.write(NODES + 0x40 * i, struct.pack("<QIIQQ", INFO + 0x300 * i, k, 0,
                                                              *(NODES + 0x40 * n if n is not None else 0 for n in (left, right))))
                    w.write(va(DATABASES[server]), struct.pack("<Qi", NODES, locked))
                out.append({"args": [key, server], "setup": setup})
    return out


CASES[3]["inputs"] = find_inputs()
