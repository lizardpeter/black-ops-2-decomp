"""AI actors' script commands (game/actor_script_cmd.cpp) and the ones about path nodes (game/pathnode.cpp), Store build.

Inputs come from the original functions (auto.py): a made-up actor and path nodes, and made-up results from the script
argument functions they call.
"""
import functools
import math
import struct

from auto import POOL, auto
from harness import OBJECTS
from store_globals import at
from test_cl_input import floorf_import
from unicorn import x86_const as X

auto = functools.partial(auto, builds=["t6mp_msstore"])

SERVER_VM = 0x142483EF0  # gScrVmPub[SCRIPTINSTANCE_SERVER]
SCR_CONST = 0x141EF6A00
ENTITIES = 0x141DEB320
LEVEL = 0x141D05980
WORLD = 0x140A566C8  # gameWorldCurrent
ACTOR = OBJECTS + 0x60000  # an actor_t
NODES = OBJECTS + 0x70000  # 32 path nodes
LINKS = OBJECTS + 0x74000  # and 8 links for each
SENTIENTS = OBJECTS + 0x78000
ENT = POOL + 0x2000
state = {}


def strings(w, rnd):
    w.u64(at(0x142275610), POOL)  # the string table: ids up to a few thousand stay in made-up memory


def stack(w, rnd):
    strings(w, rnd)
    w.write(SERVER_VM + 0x30, struct.pack("<I", rnd.randrange(4)))
    top = POOL + 0x3000
    w.u64(SERVER_VM + 0x20, top)
    w.u64(SERVER_VM + 0x08, top if rnd.random() < 0.1 else top + 0x100)
    state["w"], state["n"], state["seed"] = w, 0, rnd.randrange(1000)


def cycle(*values):
    """Results for each call in turn, the same in both runs."""
    def give(mu):
        state["n"] += 1
        return values[(state["n"] * 7 + state["seed"]) % len(values)]
    return give


def floats(rnd, n):
    return struct.pack(f"<{n}f", *(rnd.uniform(-900, 900) for _ in range(n)))


def actor(w, rnd):
    stack(w, rnd)
    w.write(ACTOR, b"".join(struct.pack("<I", rnd.randrange(1 << 32) if rnd.random() < 0.5 else rnd.randrange(3))
                            for _ in range(0x2000 // 4)))
    w.u64(ACTOR + 8, ENT)
    w.u64(ACTOR + 0x10, SENTIENTS + 0xA0 * 5)
    w.write(ENT, struct.pack("<I", 7))
    w.write(ENT + 0x134, floats(rnd, 6))
    level = rnd.randrange(6)
    w.write(ACTOR + 0x4C, struct.pack("<I", level))
    w.write(ACTOR + 0x1C + 4 * level, struct.pack("<I", rnd.choice((1, 1, 1, 2))))
    w.write(ACTOR + 0x99C, struct.pack("<h", rnd.choice((-1, 0, 1, 1, 9))))
    w.write(ACTOR + 0xA34, struct.pack("<i", rnd.choice((0, 1, -2))))
    w.write(ACTOR + 0x2AB, bytes([rnd.randrange(2)]))
    w.write(ACTOR + 0x298, struct.pack("<f", rnd.choice((0.0, 19.5, 20.0, 35.0, float("nan")))))
    w.write(ACTOR + 0x608, struct.pack("<I", rnd.choice((8, 8, 0, 3))))
    w.write(ACTOR + 0xCA8, struct.pack("<H", rnd.choice((0, 0, 3))))
    w.write(ACTOR + 0xC78, floats(rnd, 3))
    w.write(ACTOR + 0x1EE4, struct.pack("<I", rnd.choice((0x3FF, 5))))
    w.write(ACTOR + 0x1EF4, struct.pack("<3f", rnd.choice((0.0, 1.0, -0.5)), rnd.choice((0.0, 0.25, -1.0)), 1.0))
    w.u64(LEVEL + 0x48, SENTIENTS)
    for n in range(8):  # the sentients, and the entities that have them
        w.write(SENTIENTS + 0xA0 * n + 0x40, struct.pack("<H", rnd.choice((0, 1, 3, 8))))
        w.u64(ENTITIES + 0x368 * n + 0x168, rnd.choice((0, SENTIENTS + 0xA0 * n, SENTIENTS + 0xA0 * n)))
        w.write(ENTITIES + 0x368 * n, struct.pack("<I", n))


def get_actor(mu):
    return ACTOR


def vector(mu):
    n = mu.reg_read(X.UC_X86_REG_RDX)
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<3f", 10.75 + n * 400, -20.5, 1e5 * (n + 1)))


def contents(callee, *registers, result=None):
    """A fake that keeps the vectors it is given (on the caller's stack) where the two runs' memory is compared."""
    def run(mu):
        for r in registers:
            state["w"].m.program_write(POOL + 0x1F000 + 12 * state["n"], bytes(mu.mem_read(mu.reg_read(r), 12)))
            state["n"] += 1
        return result(mu) if result else None
    return {callee: run}


def entity(mu):
    return (state["seed"] % 9 // 8) << 16 | state["seed"] % 8


def command(name, setup=actor, fakes=None, **more):
    return auto(name, setup=setup, seeds=more.pop("seeds", 240),
                fakes={"Actor_Get": get_actor, "Scr_GetEntityRef": entity, "Scr_GetVector": vector, **(fakes or {})}
                if setup is actor or "Actor_Get" in (fakes or {}) else fakes, **more)


VECTOR = {"Scr_GetVector": "iix"}
FLOOR = {"api-ms-win-crt-math-l1-1-0.dll!floorf": (floorf_import, 0)}  # the recon calls it; the Store inlines it
CASES = [
    # the original leaves what is in Scr_GetAnim's third register, which only its error returns
    command("ActorCmd_SetLookAtAnimNodes", observe={"Scr_GetAnim": "iix"}, calls={"Scr_GetAnim": "i:iix"}),
    command("ActorCmd_SetLookAt", fakes={"Scr_GetFloat": cycle(0.0, 20.0, 20.5, 180.0, float("nan"))}, observe=VECTOR),
    command("ActorCmd_ReacquireMove"),
    command("ActorCmd_LastKnownTime"),
    command("ActorCmd_LerpPosition", keep=("AngleNormalize360",), observe=VECTOR, imports=FLOOR),
    command("ActorCmd_SetGoalVolume"),
    command("ActorCmd_GetPerfectInfo"),
]


def names(*ids):
    """Scr_GetConstString gives one of these strings, for each call in turn."""
    return {"Scr_GetConstString": cycle(*ids)}


def stances(w, rnd):
    actor(w, rnd)
    for at_, i in ((0xE0, 0x101), (0x38, 0x102), (0xBE, 0x103)):  # stand, crouch, prone
        w.write(SCR_CONST + at_, struct.pack("<H", i))


def species(w, rnd):
    actor(w, rnd)
    w.write(SCR_CONST + 0x10, struct.pack("<H", 0x105))  # all
    for i in range(4):
        w.u64(0x14090CA48 + 8 * i, POOL + 0x3800 + 2 * i)
    w.write(POOL + 0x3800, struct.pack("<4H", 0x101, 0x102, 0x103, 0x101))


def anim_states(w, rnd):
    actor(w, rnd)
    for i in range(47):
        w.u64(0x140D2D870 + 16 * i, POOL + 0x3800 + 2 * i)
    w.write(POOL + 0x3800, struct.pack("<47H", *(0x100 + i for i in range(47))))
    w.write(ENT + 0x90, struct.pack("<H", rnd.choice((0, 0x100, 0x1FF, 0xFFFF))))


def asd(w, rnd):
    actor(w, rnd)
    definition, states = POOL + 0x3800, POOL + 0x3900
    w.write(ENT + 0x6A, struct.pack("<H", 0x100 + rnd.randrange(32)))
    w.write(0x143BFA200, struct.pack("<Q", definition) * 32)
    w.write(definition + 8, struct.pack("<HH", rnd.choice((0, 0x90)), rnd.randrange(6)))
    w.u64(definition + 0x10, states)
    w.write(states, b"".join(struct.pack("<HHBBxxQ", 0x100 + rnd.randrange(4), 0, 0, rnd.randrange(256), 0)
                             for _ in range(8)))


ACTOR_GET = {"Actor_Get": get_actor}
CASES += [
    command("ActorCmd_AllowedStances", stances, {**ACTOR_GET, **names(0x101, 0x102, 0x103, 0x99, 0, 0x101)}),
    command("ActorCmd_SetTalkToSpecies", species, {**ACTOR_GET, **names(0x101, 0x102, 0x103, 0x105, 0x99, 0)}),
    command("ActorCmd_SetAnimState", anim_states, {**ACTOR_GET, **names(0x100, 0x101, 0x12E, 0x12F, 0, 0x110)}),
    command("ActorCmd_GetAnimSubStateCountFromASD", asd, {**ACTOR_GET, **names(0x100, 0x101, 0x103, 0x10101, 0x20, 0)}),
]


def atan2f(m, mu):
    y, x = (struct.unpack("<f", struct.pack("<I", mu.reg_read(r) & 0xFFFFFFFF))[0]
            for r in (X.UC_X86_REG_XMM0, X.UC_X86_REG_XMM1))
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", math.atan2(y, x)))[0])


CASES.append(command("ActorCmd_GetHitYaw", imports={"api-ms-win-crt-math-l1-1-0.dll!atan2f": (atan2f, 2)}))


# game/pathnode.cpp
def nodes(w, rnd):
    stack(w, rnd)
    w.u64(at(WORLD), POOL + 0x3800)
    w.u64(POOL + 0x3810, NODES)
    for n in range(32):
        node = NODES + 0xB0 * n
        w.write(node, struct.pack("<II", rnd.choice((0, 1, 1, 2, 9, 0x13, 0x13, 0x14)),
                                  rnd.choice((0, 0, 0, 0x40, 0x100, 0x4000, 0xFFFFFFFF))))
        w.write(node + 8, struct.pack("<4H", *(rnd.choice((0, 0x101, 0x102, 0x103)) for _ in range(4))))
        w.write(node + 0x20, floats(rnd, 3))
        w.write(node + 0x44, struct.pack("<H", rnd.randrange(9)))
        w.u64(node + 0x48, LINKS + 0x80 * n)
        w.write(node + 0x58, struct.pack("<3i", *(rnd.choice((0, 5, -5)) for _ in range(3))))
        w.write(node + 0x64, struct.pack("<I", rnd.choice((0, 0xFFFFFFFF, rnd.randrange(1 << 32)))))
        w.write(node + 0x74, struct.pack("<h", rnd.randrange(5)))
        for i in range(8):
            w.write(LINKS + 0x80 * n + 0x10 * i, struct.pack("<fHBBBBBBBB", rnd.uniform(1, 500), rnd.randrange(6),
                                                             rnd.choice((1, 1, 2, 0)), *(rnd.randrange(256) for _ in range(7))))
    for n in range(8):
        w.u64(ENTITIES + 0x368 * n + 0x170, rnd.choice((0, POOL)))
        w.write(ENTITIES + 0x368 * n, struct.pack("<I", n))
    state["nodes"] = [NODES + 0xB0 * rnd.randrange(32) for _ in range(2)]


# Scr_GetPathnode's first argument isn't read: it always asks the server's VM
NODE = {"Scr_GetPathnode": lambda mu: state["nodes"][mu.reg_read(X.UC_X86_REG_RDX) & 1], "Scr_GetEntityRef": entity}
READ = {"Scr_GetPathnode": "xi"}
TEAMS = {"Scr_GetTeam": cycle(0, 1, 2, 3, 7, 8, 9, 0xFFFFFFFF), "Scr_GetInt": cycle(0, 1, 1, 0, 0, 5, 1)}


def priority(w, rnd):
    nodes(w, rnd)
    for i in range(10):
        w.write(0x140A7B170 + 16 * i, struct.pack("<I", 0x13 + i))
        w.u64(0x140A7B178 + 16 * i, w.cstr(f"type {i}"))


def link_text(mu):
    """va's six numbers, compared through memory: the last three are on the stack."""
    m = state["w"].m
    m.program_write(POOL + 0x1F000, struct.pack("<3Q", *(mu.reg_read(r) for r in (
        X.UC_X86_REG_RDX, X.UC_X86_REG_R8, X.UC_X86_REG_R9))) + bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RSP) + 0x28, 24)))
    return POOL


def get_node(w, rnd):
    nodes(w, rnd)
    w.write(0x144265280 + 0x5004, struct.pack("<I", rnd.choice((0, 1, 5, 12))))
    for i in range(3):  # target name, link name and note, one of them a field of another type
        w.write(0x140A7B210 + 0x30 * i + 0x10, struct.pack("<qII", 8 + 2 * i, 2, 5 if i < 2 else 4))
    state["offset"] = rnd.choice((0, 1, 2, 0xFFFFFFFF))
    state["string"] = rnd.choice((0x101, 0x102, 0x103, 0x104, 0))


CASES += [
    auto("Scr_SetNodePriority", setup=priority, seeds=160, fakes=NODE, observe=READ),
    auto("Scr_SetTurretNode", setup=nodes, seeds=160, fakes=NODE, observe=READ),
    auto("Scr_CanClaimNode", setup=nodes, seeds=240, fakes={**NODE, **TEAMS}, observe=READ),
    auto("ScrCmd_SetDangerousNode", setup=nodes, seeds=400, fakes=TEAMS),
    auto("ScrCmd_IsDangerousNode", setup=nodes, seeds=400, fakes=TEAMS),
    # the original calls it knowing that its third argument is set, and leaves the register
    auto("Scr_LinkNodes", setup=nodes, seeds=240, fakes={**NODE, "va": link_text},
         observe={**READ, "va": "t", "pathnode_resized_links_add": "qqx"}),
    auto("Scr_GetNode", setup=get_node, seeds=240, fakes={"Scr_GetOffset": lambda mu: state["offset"],
                                                          "Scr_GetConstString": lambda mu: state["string"] * (mu.reg_read(X.UC_X86_REG_RDX) == 0 or state["seed"] % 5 > 0)}),
]


def disconnected():
    def setup(w, rnd):
        nodes(w, rnd)
        w.write(ENT + 0x1A4, struct.pack("<I", rnd.randrange(1 << 32)))
        count = rnd.randrange(6)
        w.write(ENT + 0x338, struct.pack("<H", 20 if count else 0))
        info = 0x144265280
        for i in range(count):  # the entity's list: 20, 21, ..., back to 20 through prev
            w.write(info + 8 * (20 + i), struct.pack("<4H", rnd.randrange(32), rnd.randrange(6),
                                                     20 + (i - 1) % count, 21 + i if i + 1 < count else 0))
        w.write(info, struct.pack("<4H", 0, 0, 3, 1))  # the free ones: 1, 2, 3
        for i in (1, 2, 3):
            w.write(info + 8 * i, struct.pack("<4H", 0, 0, i - 1, (i + 1) % 4))
    case = auto("Path_ConnectPathsForEntity", setup=setup, seeds=240)
    for one in case["inputs"]:
        one["args"] = [("q", ENT)]
    return case


CASES.append(disconnected())


def reacquire(w, rnd):
    actor(w, rnd)
    node = (NODES, rnd.random() < 0.9)
    w.write(NODES + 0x20, floats(rnd, 3))
    state["nodes"] = [NODES, NODES]
    state["yes"] = [rnd.random() < 0.8 for _ in range(4)]


def eye(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<3f", 1.5, 2.5, -3.5))


# the branch for no target when it asks where the target looks (14054180F) can't be taken: it has checked by then
CASES.append(auto("ActorCmd_UseReacquireNode", setup=reacquire, seeds=400, fakes={
    **NODE, **ACTOR_GET, "Actor_KeepClaimedNode": lambda mu: not state["yes"][0],
    "Path_CanClaimNode": lambda mu: state["yes"][1], "Actor_FindPathToNode": lambda mu: state["yes"][2],
    "Sentient_GetEyePosition": eye, "G_EntityCentroid": eye,
    **contents("Actor_CanSeePointFrom", X.UC_X86_REG_RDX, X.UC_X86_REG_R8, result=lambda mu: state["yes"][3])},
    # Actor_FindPathToNode: the last two are 0 at this call, compiled into the Store's
    observe={**READ, "Sentient_GetEyePosition": "qx", "G_EntityCentroid": "qx", "Actor_CanSeePointFrom": "qxxi",
             "Actor_FindPathToNode": "qqxx"}))


def predicted():
    def setup(w, rnd):
        actor(w, rnd)
        w.u64(ENT + 0x2D0, rnd.choice((0, 0, POOL)))
        w.write(0x143FCE1A0 + 2 * 7, struct.pack("<h", rnd.choice((0, 3, 3, 3))))
        w.u64(0x143F85390 + 0x90 * 3, rnd.choice((0, POOL + 0x3800, POOL + 0x3800)))
        w.write(POOL + 0x3808, struct.pack("<H", rnd.choice((0, 9, 9))))

    def sync(mu):  # the time and the cycle it starts from, on the caller's stack
        state["w"].m.program_write(POOL + 0x1F000, bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_R8), 4)) + bytes(
            mu.mem_read(mu.reg_read(X.UC_X86_REG_R8) + 8, 2)))
    return auto("ActorCmd_PredictOriginAndAngles", setup=setup, seeds=240,
                fakes={"Actor_Get": get_actor, "XAnimUpdateOldTime": sync}, observe={"XAnimUpdateOldTime": "qixfbx"})


CASES.append(predicted())
