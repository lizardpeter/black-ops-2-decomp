"""game_mp/g_utils_mp.cpp: G_Spawn (the server, Store MP and ZM).

G_InitGentity is faked and observed with the entity it is given and that entity's nextFree (the table is in scratch
memory, whose writes the harness doesn't journal), as are Com_Error and the server's G_PrintEntities;
SV_LocateGameData runs (the server's own; the Store inlines it), so its writes to sv are compared. The inputs cover
the free list (empty, one entity, several, its head freed at each side of 500 ms before level.time, including times
that wrap), the table's size below, at and around the 1022-entity limit (the head reused early when the table is
nearly full, Com_Error when it is full and nothing can be reused), and random tables.
"""
import random
import struct

import symbols
from harness import OBJECTS

BUILDS = ["CoDMPServer_PC", "t6mp_msstore", "t6zm_msstore"]
STATE = {}
ENTS = OBJECTS                     # 1024 gentity_t
CLIENTS = OBJECTS + 0x100000       # gclient_t array
ACTORS = OBJECTS + 0x180000        # actor_t array
# per build: sizeof(gentity_t), eventTime, nextFree; level's gentities, num_entities, firstFreeEnt, lastFreeEnt,
# actors, time; pointer size
LAYOUT = {"CoDMPServer_PC": (0x31C, 0x18C, 0x30C, 0x4, 0xC, 0x10, 0x14, 0x2C, 0x798, 4),
          "t6mp_msstore": (0x368, 0x1A8, 0x350, 0x8, 0x14, 0x18, 0x20, 0x50, 0x7D0, 8),
          "t6zm_msstore": (0x368, 0x1A8, 0x350, 0x8, 0x14, 0x18, 0x20, 0x50, 0x7D0, 8)}


def va(build, name):
    hit = symbols.resolve(build, name)
    assert hit, f"{name} not identified in {build}"
    return hit[0]


def setup(build, p):
    size, event, nxt, o_ents, o_num, o_first, o_last, o_actors, o_time, ptr = LAYOUT[build]
    fmt = "<I" if ptr == 4 else "<Q"

    def ent(i):
        return ENTS + size * i

    def run(w):
        STATE.update(m=w.m, build=build)
        level = va(build, "?level@@3Ulevel_locals_t@@A")
        w.write(level, struct.pack(fmt, CLIENTS))
        w.write(level + o_ents, struct.pack(fmt, ENTS))
        w.write(level + o_num, struct.pack("<i", p["num"]))
        w.write(level + o_actors, struct.pack(fmt, ACTORS))
        w.write(level + o_time, struct.pack("<i", p["time"]))
        free = p["free"]
        for k, (i, t) in enumerate(free):
            w.write(ent(i) + event, struct.pack("<i", t))
            w.write(ent(i) + nxt, struct.pack(fmt, ent(free[k + 1][0]) if k + 1 < len(free) else 0))
        w.write(level + o_first, struct.pack(fmt, ent(free[0][0]) if free else 0))
        w.write(level + o_last, struct.pack(fmt, ent(free[-1][0]) if free else p["last"]))
    return run


def params():
    r = random.Random(1489)
    out = []
    for num in (0, 1, 18, 500, 1020, 1021, 1022, 1023):
        out.append(dict(num=num, time=50000, free=[], last=0))
        out.append(dict(num=num, time=50000, free=[], last=0x5A5A5A5A))  # a stale tail the original leaves
        for age in (0, 1, 499, 500, 501, 100000):
            out.append(dict(num=num, time=50000, free=[(max(num - 1, 0) // 2, 50000 - age)], last=0))
            out.append(dict(num=num, time=50000, free=[(3, 50000 - age), (7, 50000), (9, 0)], last=0))
    for time, event in ((0, -500), (0, -499), (-0x80000000, 0x7FFFFE0C), (-0x80000000, 0x7FFFFE0D),
                        (0x7FFFFFFF, -0x80000000), (499, 0), (500, 0), (-5, -505), (-5, -504)):
        for num in (100, 1022):
            out.append(dict(num=num, time=time, free=[(4, event), (5, event)], last=0))
    for _ in range(200):
        num = r.choice([r.randrange(0, 1023), 1021, 1022])
        time = r.randrange(-1000, 1 << 24)
        idx = r.sample(range(0, max(num, 1)), min(r.randrange(0, 5), max(num, 1)))
        free = [(i, time - r.randrange(-100, 2000)) for i in idx]
        out.append(dict(num=num, time=time, free=free, last=0))
    return out


def init_gentity(mu):
    """G_InitGentity: records the entity's nextFree, which G_Spawn cleared on the reuse path."""
    m = STATE["m"]
    size, event, nxt, *_rest, ptr = LAYOUT[STATE["build"]]
    e = m._arg(mu, 0, "q") & (0xFFFFFFFF if ptr == 4 else (1 << 64) - 1)
    m.observed.append(("nextFree", int.from_bytes(bytes(mu.mem_read(e + nxt, ptr)), "little")))
    return 0


def by_build(build):
    server = build == "CoDMPServer_PC"
    ptr = "i" if server else "q"
    fakes = {"G_InitGentity": init_gentity, "Com_Error": lambda mu: 0}
    observe = {"G_InitGentity": ptr, "Com_Error": "is"}
    if server:
        fakes["G_PrintEntities"] = lambda mu: 0
        observe["G_PrintEntities"] = ""
    return {"ret": "uint" if server else "uint64", "fakes": fakes, "observe": observe,
            "inputs": [{"args": [], "setup": setup(build, p)} for p in params()]}


CASES = [{"name": "G_Spawn", "ret": "uint64", "builds": BUILDS, "inputs": [],
          "by_build": {b: by_build(b) for b in BUILDS}}]
