"""The client scripts' commands (cgame/cg_scr_main.cpp, cgame_mp/cg_scr_main_mp.cpp), Store build.

As test_script_functions.py, whose made-up parts these use, with the client's state in place of the server's: a cg_t, the
client's entities (some of the server's numbers and some of the client's own, from 1024 on), the models and effects it has,
and the script VM's second instance.

Branches no input can reach: a second local client (MAX_LOCAL_CLIENTS is 1: the local client loops end after one), cgArray
null after it was read through (CG_GetLocalClientFromEntity in GetCamPos and GetCamAngles), an entity's address compared
with null, "" copied by CScr_flushGump running out of room, and "fx/" ending before its third character (CScr_LoadedFX).
"""
import functools
import random
import struct

from unicorn import x86_const as X

import test_script_functions as server
from auto import POOL, auto
from harness import OBJECTS
from test_script_functions import WORD_IDS, log, made, numbers, text

auto = functools.partial(auto, builds=["t6mp_msstore"])

CG, ENTITIES = OBJECTS + 0xF5000, OBJECTS + 0xF4000  # the cg_t lies where entities nobody asks for would be
ENTITY_SIZE, CG_SIZE = 0x3D8, 0x8B480
CGS, SNAPSHOT, MODELS, VEHICLES, NITROUS = OBJECTS + 0x60000, OBJECTS + 0x64000, POOL + 0x1000, OBJECTS + 0x68000, OBJECTS + 0x6C000
CG_ARRAY, CGS_ARRAY, CG_ENTITIES = 0x140E53A20, 0x140E53B70, 0x140E4F8E0
CLIENT_UI, SESSION_MODES = 0x140E61790, 0x143ED9A14
VM = 0x142483EF0 + 0x4440  # gScrVmPub[SCRIPTINSTANCE_CLIENT]
STACK = POOL + 0x1F800
CONFIGSTRINGS, CONFIGSTRING_DATA = 0x142D01494, 0x142D06C3C  # cls.gameState
VEHICLE_DEFS = 0x14265D0B0


def client_entity(w, rnd, at, number, kinds=(1, 5, 6, 10, 12, 13, 14, 14, 15, 16, 18)):
    w.write(at, numbers(rnd, ENTITY_SIZE))
    w.write(at + 0x40, struct.pack("<6f", *(rnd.uniform(-500, 500) for _ in range(6))))
    w.write(at + 0x4, b"\0")
    w.write(at + 0x1F4, struct.pack("<iI", number, rnd.choice((0, 0, 4, 8, 12, 0x40000, 0x40008))))
    w.write(at + 0x24C, struct.pack("<i", rnd.choice((0, 1, 2, 3, 4))))
    w.write(at + 0x284, struct.pack("<hB", rnd.randrange(47) | rnd.choice((0, 0x100)), rnd.randrange(3)))
    w.write(at + 0x2CC, struct.pack("<H", rnd.choice(kinds) if rnd.random() < 0.9 else rnd.randrange(24)))
    w.write(at + 0x3CC, bytes([rnd.choice((2, 2, 2, 3, 0, 1))]))
    w.write(at + 0x2FC, struct.pack("<4H", *(rnd.choice((0, 3, 9)) for _ in range(4))))
    for field in (0x308, 0x310, 0x320):
        w.u64(at + field, 0 if rnd.random() < 0.4 else POOL + 0x18 * rnd.randrange(256))
    w.u64(at + 0x318, 0 if rnd.random() < 0.3 else NITROUS)
    w.u64(at + 0x328, 0 if rnd.random() < 0.3 else NITROUS + 0x600)


def world(w, rnd, kinds=None):
    more = {"kinds": kinds} if kinds else {}
    server.words(w, rnd)
    server.constants(w, rnd)
    # the VM: some arguments, and (mostly) room for a result
    for i in range(-10, 12):
        w.write(STACK + 8 * i, struct.pack("<ii", rnd.choice((0, 1, 2, 2, 3, 6, 7, 7, 4)), rnd.randrange(200)))
    w.u64(VM + 0x20, STACK)
    w.u64(VM + 8, STACK if rnd.random() < 0.12 else STACK + 0x100)
    w.write(VM + 0x2C, struct.pack("<II", rnd.randrange(3), rnd.choice((0, 1, 1, 2, 2, 3, 3, 4, 5, 6, 7, 8, 9, 10))))
    # the client
    w.u64(CG_ARRAY, CG)
    w.u64(CG_ENTITIES, ENTITIES)
    w.u64(CGS_ARRAY, CGS)
    w.write(CG, struct.pack("<ii", rnd.randrange(4), rnd.randrange(3)))
    w.u64(CG + 0x30, 0 if rnd.random() < 0.1 else SNAPSHOT)
    w.write(SNAPSHOT + 0x28, struct.pack("<I", rnd.choice((2, 4, 6, 6, 0, 1))))
    w.write(SNAPSHOT + 0x1B0, struct.pack("<i", rnd.randrange(4)))
    w.write(CG + 0x480A8 + 0x1A0, struct.pack("<i", rnd.randrange(4)))
    w.write(CG + 0x4808C, struct.pack("<i", rnd.randrange(100000)))
    client_entity(w, rnd, CG + 0x4AAB8, rnd.randrange(4), **more)
    for start, end in ((0x4D8F0, 0x4DBC0), (0x649D0, 0x64B04), (0x6AA40, 0x6AE40), (0x6AE40, 0x6B440), (0x6B778, 0x6B7A0), (0x84A48, 0x84A50)):
        w.write(CG + start, numbers(rnd, end - start))
    for i in range(18):
        w.write(CG + 0x6B988 + 0x870 * i + 0x614, struct.pack("<i", rnd.choice((0, 1, 2, 3, 0x3FF, 0x3FF))))
    w.write(CG + 0x83C70, numbers(rnd, 0xC30))
    for i in range(64):
        w.u64(CG + 0x83A70 + 8 * i, 0 if rnd.random() < 0.3 else POOL + 0x2000 + 8 * i)
    for i in (0, 1, 2, 3, 0x3FE, 0x3FF, 0x400, 0x401, 0x402, 0x403, 0x420):
        client_entity(w, rnd, ENTITIES + ENTITY_SIZE * i, i, **more)
    # what it has loaded: models by some of the words' names, effects
    for i in range(6):
        w.u64(CGS + 0x2D0 + 8 * rnd.choice((0, 1, 2, 40, 511)), 0 if rnd.random() < 0.3 else MODELS + 0x200 * i)
        w.write(MODELS + 0x200 * i, struct.pack("<Q", POOL + 24 * rnd.choice(made["words"]) + 4))
        w.u64(MODELS + 0x200 * i + 0x110, 0 if rnd.random() < 0.3 else POOL)
    for i in range(196):
        w.u64(CGS + 0x12D0 + 8 * i, POOL + 0x3000 + 8 * i)
    w.write(CLIENT_UI, struct.pack("<i", rnd.choice((0, 1, 1, 1, 3, 1, 1, 1, 1))))
    w.write(CLIENT_UI + 0x458, struct.pack("<i", rnd.randrange(2)))
    w.write(SESSION_MODES, struct.pack("<I", rnd.choice((0x10, 0x10, 0x10, 0, 4))))
    for i in range(32):
        at = VEHICLES + 0xE00 * (i % 3)
        w.u64(VEHICLE_DEFS + 8 * i, at)
    for i in range(3):
        w.write(VEHICLES + 0xE00 * i, numbers(rnd, 0x200))
        w.write(VEHICLES + 0xE00 * i + 8, struct.pack("<h", rnd.randrange(7)))
    w.write(NITROUS, numbers(rnd, 0x700))
    for i in range(6):
        w.write(NITROUS + 8 + 0x10 * i, struct.pack("<i", rnd.choice((0, 1, 2, 2, 3))))
        w.u64(NITROUS + 0x438 + 8 * i, 0 if rnd.random() < 0.3 else NITROUS + 0x700)
        w.write(NITROUS + 0x610 + 4 * i, struct.pack("<i", rnd.choice((0, 0, 1, 5, 30, 31, 32, -1))))
    w.write(NITROUS + 0x7C0, struct.pack("<I", rnd.randrange(4)))
    w.u64(NITROUS + 0x220, NITROUS + 0x800)
    w.write(NITROUS + 0x85C, struct.pack("<f", rnd.choice((5.0, 10.0, 20.0))))
    w.write(NITROUS + 0x228, struct.pack("<ff", rnd.choice((0.9, 0.95, 1.0, 0.95, 0.5)), rnd.random()))
    w.write(NITROUS + 0x240, struct.pack("<f", rnd.choice((0.0, 5.0, 10.0, 15.0))))
    w.write(NITROUS + 0x480, struct.pack("<ff", rnd.uniform(-2, 2), rnd.choice((0.5, 1.0, 3.0))))


def dedicated(mu):
    return made["rnd"].random() < 0.07


def config_strings(w, rnd, start, count):
    """Some of the words among `count` configstrings, the rest empty."""
    w.write(CONFIGSTRING_DATA, b"\0")
    for i in range(count):
        w.write(CONFIGSTRINGS + 4 * (start + i), struct.pack("<i", 0))
    for n in range(6):
        w.write(CONFIGSTRING_DATA + 64 * (n + 1), text(w.m, POOL + 24 * rnd.choice(made["words"][1:]) + 4).encode() + b"\0")
        w.write(CONFIGSTRINGS + 4 * (start + rnd.choice((0, 1, count // 2, count - 1))), struct.pack("<i", 64 * (n + 1)))


def ending(*parts):
    """fakes: errors whose text contains one of `parts` end the run, for one after which the original goes on into memory
    it doesn't own. Any other lets it go on, as Scr_ErrorInternal may."""
    def message(mu):
        made["stop"] = any(part in text(made["machine"], mu.reg_read(X.UC_X86_REG_RDX)) for part in parts)

    def internal(mu):
        if made.pop("stop", False):
            made["machine"].end_call()

    return {"Scr_SetErrorMessage": message, "Scr_ErrorInternal": internal}


def arguments(**kinds):
    """fakes: Scr_GetInt, or Scr_GetFloat (ints=, floats=: a tuple of choices for each argument)."""
    def fake(choices):
        def get(mu):
            index = mu.reg_read(X.UC_X86_REG_EDX)
            return made["rnd"].choice(choices[min(index, len(choices) - 1)])
        return get
    return {name: fake(choices) for key, name in (("ints", "Scr_GetInt"), ("floats", "Scr_GetFloat"))
            if (choices := kinds.get(key))}


FAKES = {**server.FAKES, "Com_IsDedicatedServer": dedicated, "Scr_AddVector": server.log_vectors(X.UC_X86_REG_RDX)}
for unused in ("GetEntity", "GetPlayerEntity"):
    del FAKES[unused]


# what looks a name up: the comparison is the game's own
SEARCHES = ("CScr_PrecacheRumble", "CScr_LoadedFX", "CScr_Attach", "CScr_SpawnDynEnt", "CScr_AddZombieBoxWeapon", "CScrCmd_ShellShock",
            "CScr_SetMixerLightModels", "CScr_SetMixerSpinModels")


def case(name, setup=None, seeds=150, fakes=None, observe=None, imports=None, kinds=None, ends=(), ask=(), **more):
    def both(w, rnd):
        made.clear()
        made["rnd"], made["machine"] = random.Random(f"{name} {rnd.random()} results"), w.m
        world(w, rnd, kinds)
        made["ask"] = [0x100 + (o >> 1) for o in ask] or made["consts"][:8]
        if setup:
            setup(w, rnd)

    if name in SEARCHES:
        more["keep"] = ("I_stricmp", *more.get("keep", ()))
    fakes = {**FAKES, **(ending(*ends) if ends else {}), **(fakes or {})}
    observe = {**server.OBSERVE, "Scr_AddVector": "ix", **(observe or {})}
    fakes.pop(name, None)
    observe.pop(name, None)
    return auto(name, setup=both, seeds=seeds, fakes=fakes, observe=observe, imports={**server.IMPORTS, **(imports or {})}, **more)


NONE = "not an entity"  # what follows reads the entity there isn't
NO_CLIENT = "is not a local client."  # ... reads another client's state, which nobody has


def entity(name, *kinds, **more):
    """A command of an entity, mostly of the kinds it takes."""
    return case(name, kinds=kinds * 3 + (1, 6, 14, 16) if kinds else None, ends=(NONE, *more.pop("ends", ())), **more)


def field(name, *kinds, **more):
    """A field's getter or setter: the entity, and the table's entry."""
    def setup(w, rnd):
        w.write(FIELD, struct.pack("<QIiiiQQ", POOL + 24 * rnd.choice(made["words"]) + 4, 0, rnd.randrange(0x100), 4, rnd.randrange(12), 0, 0))
    out = case(name, args="00", setup=setup, kinds=kinds * 3 + (1, 6, 14, 16), **more)
    for entry in out["inputs"]:
        entry["args"] = [("q", ENTITIES), ("q", FIELD)]
    return out


FIELD = POOL + 0x19000
WHEELS = tuple(range(0x304, 0x310, 2))


def sound_commands(name):
    values = tuple(struct.unpack("<f", struct.pack("<I", v))[0] for v in (0x7F800000, 0xFF800000, 0x7F7FFFFF)) + (0.0, 1.0, -1.0, 0.25)

    def setup(w, rnd):
        w.write(0x1424A3584, struct.pack("<i", rnd.choice((0, 1, 1, 1))))
    return case(name, setup=setup, fakes={**arguments(floats=(values,)), "SND_GetNewCommand": lambda mu: 0 if made["rnd"].random() < 0.1 else POOL + 0x6000})


def dynents(w, rnd):
    w.write(0x141EF8680 + 0x1B0, struct.pack("<3H", rnd.choice((0, 5, 0xFEFF)), rnd.randrange(4), rnd.randrange(4)))
    for i in range(2):
        w.u64(0x141EF8680 + 0x1C0 + 8 * i, POOL + 0x8000 + 0x400 * i)
        for n in range(4):
            w.write(POOL + 0x8000 + 0x400 * i + 0x70 * n + 0x6C, struct.pack("<H", rnd.choice(made["words"])))


def gumps(w, rnd):
    for i in range(12):
        w.u64(0x1413C93C8 + 8 * i, 0 if rnd.random() < 0.2 else POOL + 0x7000 + 0x100 * i)


def anim_states(w, rnd):
    """The tables of the animation states' names, which GScr_LoadConsts' strings fill."""
    for i in range(47):
        w.write(0x140D2D870 + 16 * i, struct.pack("<Qii", server.SCR_CONST + 2 * rnd.randrange(60), rnd.randrange(8), 0))


def fake_entities(w, rnd):
    w.write(0x142C66100, struct.pack("<24I", *(rnd.choice((0, 0xFFFFFFFF, rnd.getrandbits(32))) for _ in range(24))))


FILTERS = arguments(ints=((0, 1, 2, 7, 8, -1, 3, 4), (0, 1, 2, 3, 4, 31, 32, -1, 15, 16), (0, 1, 2, 3, 15, 16, 63, 64, 400, 401, -1)))
OVERLAYS = arguments(ints=((0, 1, 2, 2, 3, -1), (0, 1, 15, 16, 63, 64, -1), (0, 1, 2, 3, -1)))

MIXERS, MIXER_LOGIC = OBJECTS + 0x70000, 0x143C08CB8  # gLightMixerPool


def mixers(w, rnd):
    w.u64(MIXER_LOGIC, MIXERS)
    w.write(MIXERS, numbers(rnd, 3 * 0x1F0))
    for i in range(3):
        w.u64(MIXERS + 0x1F0 * i, ENTITIES + ENTITY_SIZE * rnd.randrange(4))
        for channel in range(2):
            w.u64(MIXERS + 0x1F0 * i + 8 + 0xA0 * channel + 0x98, MIXERS + 0x1F0 * i)
    for ent in [CG + 0x4AAB8] + [ENTITIES + ENTITY_SIZE * i for i in range(4)]:
        w.write(ent + 0x25C, struct.pack("<I", rnd.choice((0, 1, 1, 2, 3))))
        w.write(ent + 0x24C, struct.pack("<f", rnd.choice((0.0, 0.29, 0.3, 0.31, 1.0, float("nan")))))
    w.write(POOL + 24 * made["words"][1] + 4, b"*12\0")  # a model by its number
    for i in range(12):  # the behaviours' names, in scr_const
        name, = struct.unpack("<Q", bytes(w.m.mu.mem_read(0x1408E59D0 + 8 * i, 8)))
        w.write(name, struct.pack("<H", made["words"][2 + i % 12] if i < 8 else 0x700 + i))


def mixer(name, **more):
    # the Store compiled CG_GetMixerLightSide for argument 0 alone: nothing sets its parameter
    return entity(name, 10, 10, 10, setup=mixers, seeds=400, observe={"CG_GetMixerLightSide": "x"} if "Models" not in name and name != "CScr_SetMixerParam" else None, **more)


TREES, ANIMS, INFOS = POOL + 0xA000, POOL + 0xA100, 0x144211840


def animation(w, rnd):
    """Animation trees: the entity's own or its DObj's, or none; leaves and blends of every kind."""
    w.u64(TREES, ANIMS)
    for i in range(12):
        leaf = rnd.random() < 0.5
        w.write(ANIMS + 0x20 + 0x18 * i, struct.pack("<5H6x", 1, 0 if leaf else rnd.randrange(1, 4), 0, 0, rnd.randrange(12)))
        w.write(ANIMS + 0x30 + 0x18 * i, struct.pack("<Q", PARTS + 0x20 * rnd.randrange(2)) if leaf else
                struct.pack("<HHI", rnd.choice((0, 1, 2, 3, 0x20, 0x21)), rnd.randrange(12), 0))
        w.write(INFOS + 0x50 * i + 0x20, struct.pack("<f", rnd.random()))
    w.write(PARTS, b"\0" * 0x40)
    w.write(PARTS + 0x34, b"\1")
    for i in range(4):
        w.write(0x143FCD390 + 2 * i, struct.pack("<h", rnd.choice((0, 1, 2, 2, 2))))
    w.u64(0x143F85390 + 0x90, 0)
    w.u64(0x143F85390 + 0x120, TREES)
    for ent in [CG + 0x4AAB8] + [ENTITIES + ENTITY_SIZE * i for i in range(4)]:
        w.u64(ent + 0x308, rnd.choice((0, TREES, TREES)))
        if rnd.random() < 0.2:
            w.write(ent + 0x1F4, struct.pack("<i", 0x400))


PARTS = POOL + 0xA800
HALVES = (0.0, 0.5, 1.0, 1.5, -0.5, 1.0, float("nan"))


def animated(name, **more):
    # Scr_GetAnim doesn't read the tree it is given in the server, and nothing sets it here
    return entity(name, setup=animation, ends=("no model or animtree", *more.pop("ends", ())), seeds=300, observe={"Scr_GetAnim": "iix", **more.pop("observe", {})},
                  fakes={"Scr_GetAnim": lambda mu: made["rnd"].randrange(12) | 0x50000, "XAnimGetInfoIndex": lambda mu: made["rnd"].randrange(8),
                         **arguments(floats=((0.2,), HALVES)), **more.pop("fakes", {})}, **more)


def wheels(name, *kinds):
    def names(w, rnd):
        made["consts"] = [0x100 + i for i in range(0x400)]
    return entity(name, *kinds, setup=names, ask=WHEELS + (0x310,), seeds=250,
                  keep=("Scr_AddString",) if "Surface" in name else ())  # inlined for "none"


def players(w, rnd):
    server.dvar(w, rnd, 0x141F04878, POOL + 0x7000, kinds=(6, 7, 1, 2), values=(1, 2, 3, 18), texts=(b"3", b"2", b"0"))


def number(mu):
    """What a script gives for a number: any."""
    return made["rnd"].choice((0.0, 1.0, 0.5, 31.0, 33.0, -1.0, float("inf"), float("nan"), 32.0))


def finite(mu):
    return made["rnd"].choice((0.0, 1.0, 0.5, 31.0, 33.0, -1.0, 32.0, 2.25))


def not_finite(mu):
    server.vector(mu, more=(float("inf"), float("nan")))


def sound(w, rnd):
    w.write(0x1424A3584, struct.pack("<i", rnd.choice((0, 1, 1, 1))))
    for ent in [CG + 0x4AAB8] + [ENTITIES + ENTITY_SIZE * i for i in range(4)]:
        if rnd.random() < 0.2:
            w.write(ent + 0x40 + 4 * rnd.randrange(3), struct.pack("<f", float("nan")))


COMMAND = {"SND_GetNewCommand": lambda mu: 0 if made["rnd"].random() < 0.1 else POOL + 0x6000}
# whether it notifies: the callers leave its place on the stack as it was
SOUND = {"CG_PlaySoundWithHandle": "iixixfi"}


def sound_origin(mu):
    at = mu.reg_read(X.UC_X86_REG_R8)
    log(mu.mem_read(at, 12) if at else b"none")
    return made["rnd"].randrange(100)


def moving(w, rnd):
    for ent in [CG + 0x4AAB8] + [ENTITIES + ENTITY_SIZE * i for i in range(4)]:
        w.write(ent + 0x200, bytes([rnd.choice((0, 1, 10, 14, 3, 6, 15))]))


def saved_dvar(w, rnd):
    server.words(w, rnd, ("", "cg_fov", "a b", "x_1", "9", "$x", 'say "hi"', "a" * 1000))
    for i in range(3):
        w.write(POOL + 0x7000 + 0x100 * i + 0x14, struct.pack("<I", (0, 0x1000, 0x1001)[i]))


def isalnum(m, mu):
    c = mu.reg_read(X.UC_X86_REG_ECX)
    mu.reg_write(X.UC_X86_REG_RAX, int(chr(c & 0xFF).isalnum() and c < 128))


def log_text(register):
    def fake(mu):
        log(text(made["machine"], mu.reg_read(register)).encode("latin1")[-16:])
        log(struct.pack("<i", len(text(made["machine"], mu.reg_read(register)))))
        return POOL + 0x7000
    return fake


def translated(mu):
    at = POOL + 0x9000
    made["machine"].program_write(at, made["rnd"].choice((b"", b"Press [{+use}]", b"x" * 1023, b"y" * 1024, b"z" * 1500)).ljust(1600, b"\0"))
    return at


def replaced(mu):
    log(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX), 4))
    log(mu.mem_read(mu.reg_read(X.UC_X86_REG_R8), 4))
    log(text(made["machine"], mu.reg_read(X.UC_X86_REG_R9)).encode("latin1")[-16:])
    if made["rnd"].random() < 0.5:
        return 0
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R9), b"F")
    return 1


def boxes(w, rnd):
    full = rnd.random() < 0.1
    used = 32 if full else rnd.randrange(32)
    for i in range(32):
        w.write(0x140E5A310 + 0x18 * i, struct.pack("<H", 7 if i < used else 0))


def ropes(w, rnd):
    w.u64(0x142258358, OBJECTS + 0x72000)
    for i in range(3):
        w.write(OBJECTS + 0x72000 + 0xC78 * i, numbers(rnd, 0x3E8))
        w.write(OBJECTS + 0x72000 + 0xC78 * i + 0x73C, struct.pack("<i", rnd.choice((1, 2, 5, 25, -1))))


def curve_kind(mu):
    """AddNode, which may set the curve's type."""
    log(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX), 12))
    if made["rnd"].random() < 0.3:
        mu.mem_write(0x140A70080 + 0x2A48, struct.pack("<i", 3))


def curve_position(mu):
    mu.mem_write(mu.reg_read(X.UC_X86_REG_R8), struct.pack("<3f", 1.0, 2.0, made["rnd"].random()))


def dobjs(w, rnd):
    w.write(0x143FCD390, struct.pack("<8h", *(rnd.choice((0, 1, 2, 7, 7)) for _ in range(8))))


def dynent_made(mu):
    for register in (X.UC_X86_REG_RDX, X.UC_X86_REG_R8, X.UC_X86_REG_R9):
        log(mu.mem_read(mu.reg_read(register), 16 if register == X.UC_X86_REG_RDX else 12))
    log(mu.mem_read(struct.unpack("<Q", bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RSP) + 0x28, 8)))[0], 12))
    return made["rnd"].randrange(300)


def quat(mu):
    for i in range(3):
        log(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX) + 12 * i, 12))
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<4f", *(made["rnd"].random() for _ in range(4))))


def axis(mu):
    log(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 12))
    mu.mem_write(mu.reg_read(X.UC_X86_REG_RDX), struct.pack("<9f", *(made["rnd"].random() for _ in range(9))))


def gump_cleared(mu):
    """Dvar_SetVariant's value: a text's address, or an enumeration's number."""
    m, at = made["machine"], mu.reg_read(X.UC_X86_REG_RDX)
    kind, = struct.unpack("<i", bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX) + 0x18, 4)))
    value, = struct.unpack("<Q", bytes(mu.mem_read(at, 8)))
    log(b"text " + text(m, value).encode() if kind == 8 else struct.pack("<I", value & 0xFFFFFFFF))


def gump_dvars(w, rnd):
    gumps(w, rnd)
    for i in range(12):
        w.write(POOL + 0x7000 + 0x100 * i, struct.pack("<QQiIi", rnd.choice((0, POOL, POOL)), 0, 0, 0, rnd.choice((8, 8, 7))))


def slots(w, rnd):
    w.write(0x141EF91E4, struct.pack("<ii", rnd.choice((0, 0, 1, -1)), rnd.randrange(4)))
    for ent in [CG + 0x4AAB8] + [ENTITIES + ENTITY_SIZE * i for i in range(4)]:
        w.write(ent + 0x26E, struct.pack("<H", rnd.choice((0, 1, 2, 3)) | rnd.randrange(16) << 4))


CLIENT = (0, 0, 0, 0, 1, -1)
CASES = [
    field("CScr_ReadOnly"),
    field("VehicleCScr_GetVehicleDefField", 12, 13, 15, 11),
    field("CScr_GetVehicleClass", 12, 13, 15, 11),
    field("CScr_GetIsDog", 16, 18, 17),
    field("CScr_GetIsBigDog", 16, 18, 17),
    case("CScr_RandomIntRange"),
    case("CScr_RandomFloatRange", fakes={"Scr_GetFloat": number}),
    case("CScr_AnimateUI", fakes=arguments(ints=((0,), (0,), (0,), (0,), (0, 1, 500, -1)))),
    *(sound_commands(n) for n in ("CScr_SetSoundVolume", "CScr_SetSoundPitch", "CScr_SetSoundVolumeRate", "CScr_SetSoundPitchRate")),
    entity("CScrCmd_GetMaxSpeed", 11, 12, 15),
    entity("CScrCmd_GetThrottle", 11, 12, 15),
    entity("CScrCmd_GetBrake", 11, 12, 15),
    entity("CScrCmd_GetSteering", 11, 12, 15, ends=("PHYSICS vehicle.",)),
    entity("CScrCmd_GetLocalClientDriver", 11, 12, 15, seeds=400),
    entity("CScrCmd_IsVehiclePeelingOut", 13, 14, 15),
    case("CScr_PixBeginEvent"),
    case("CScr_PrecacheRumble", setup=lambda w, rnd: config_strings(w, rnd, 0x3F2, 0x30)),
    case("CScr_GameModeIsMode", fakes=arguments(ints=((0, 2, 6, 7, 8, -1),))),
    case("CScrCmd_SetScale", kinds=(6, 6, 6, 5), fakes=arguments(floats=((0.0, 1.0, 10.0, 0.1, 2.5, -1.0, 40.0, 1e30),))),
    entity("CScr_GetLightColor", 10, 10, 9),
    entity("CScrCmd_GetCamPos", 1, 1, 1, 2),
    entity("CScrCmd_GetCamAngles", 1, 1, 1, 2),
    case("CScrCmd_LinkTo", args="i", ranges={0: (0x3FE, 0x403)}, ask=(0x112,)),
    case("CScrCmd_Unlink", args="i", ranges={0: (0x3FE, 0x403)}, setup=lambda w, rnd: w.u64(server.at(0x142275610), POOL)),
    case("CScr_Map_Material", fakes=arguments(ints=((0, 1, 63, 64, -1),))),
    *(case(n, fakes=FILTERS, seeds=300) for n in ("CScr_Set_Filter_Pass_Material", "CScr_Set_Filter_Pass_Enabled", "CScr_Set_Filter_Pass_Quads",
                                       "CScr_Set_Filter_Pass_Constant", "CScr_Set_Filter_Bit_Flag")),
    *(case(n, fakes=OVERLAYS, seeds=300) for n in ("CScr_Set_Overlay_Material", "CScr_Set_Overlay_Constant", "CScr_Set_Overlay_Enabled")),
    case("CScrCmd_GetLocalClientNumber", seeds=300),
    case("CScr_SetFakeEntOrg", setup=fake_entities, ends=(NO_CLIENT,), fakes=arguments(ints=((0, 0, 0, 0, 1, -1), (0, 1, 2, 3, 0x20)))),

    case("CPlayerCmd_HasPerk", args="i", ranges={0: (0, 20)}, fakes={**arguments(ints=((0, 0, 1, -1),)), "BG_GetPerkIndexForName": lambda mu: made["rnd"].choice((0, 5, 0x3E, 0x3F))}),
    entity("CScr_GetVehicleHealth", 14, 13, 15),
    entity("CScr_GetHeliDamageState", 12, 12, 13),
    entity("CScr_GetAnimState", 16, 18, 17, setup=anim_states),
    entity("CScr_GetAnimStateCategory", 16, 18, 17, setup=anim_states),
    case("CScr_PlayViewmodelFX", fakes=arguments(ints=((0, 0, 0, 1, -1), (0, 1, 5, 195)))),
    case("CScr_SetRimIntensity", fakes={**arguments(ints=((0, 0, 0, 1, 2, -1),)), "Scr_GetFloat": number}),
    case("CScr_SetGenericSceneValue", fakes=arguments(ints=((0, 0, 0, 0, 0, 0, 0, 1, 2, -1), tuple(range(-1, 17)))), seeds=300),
    case("Scr_SetCustomDynEntFieldReadOnly", args="i0", setup=None),
    case("CScr_GetDynEnt", setup=dynents, seeds=300),
    case("CScr_SetDynEntEnabled", observe={"DynEntCl_Enable": "hb"}),  # an unsigned short: the callee reads cx
    case("CScr_loadGump", setup=gumps, fakes=arguments(ints=((0, 1, 11),)), calls={"Sys_GumpPrint": "v:sqq"}),
    case("CScr_useAlternateReviveIcon"),
    entity("CScr_GetStance", 1, 1, 5, 6),
    *(case(n) for n in ("CScr_UseAlternateAimParams", "CScr_ClearAlternateAimParams", "CScr_EquipFlashlight", "CScr_RemoveFlashlight")),
    case("CScr_IsExtraCam", ends=("out of range",), fakes=arguments(ints=((0, 1, 2, 3, 4, -1),))),

    # ---- the second part ----
    field("CScr_GetType", *range(0, 21)),
    field("CScr_GetSpecies", 2, 16, 18, 16, 18),
    case("CScr_IsAlive", kinds=(1, 10, 12, 13, 14, 15, 16, 17)),
    case("CScr_MakeLocalizedString", fakes={"SEH_LocalizeTextMessage": translated, "SEH_ReplaceDirective": replaced},
         observe={"SEH_LocalizeTextMessage": "ssi", "SEH_ReplaceDirective": "ixxx"}, calls={"SEH_ReplaceDirective": "b:iqqq"}),
    case("CScr_LoadedFX", setup=lambda w, rnd: (server.words(w, rnd, ("", "fx/a", "fx", "fxa", "weapon/flash", "FX/x")), config_strings(w, rnd, 0x636, 196)), seeds=400),
    case("CScr_SetSavedDvar", setup=saved_dvar, seeds=300, imports={server.STRING + "isalnum": (isalnum, 1)},
         fakes={"Dvar_FindMalleableVar": lambda mu: made["rnd"].choice((0, POOL + 0x7000, POOL + 0x7100, POOL + 0x7200, POOL + 0x7100)),
                "Dvar_SetFromStringFromSource": log_text(X.UC_X86_REG_RDX), "_Dvar_RegisterString": log_text(X.UC_X86_REG_RDX)},
         observe={"Dvar_SetFromStringFromSource": "qxi", "_Dvar_RegisterString": "sxi"}),
    case("CScr_PlaySound", fakes={**arguments(ints=(CLIENT,)), "Scr_GetFloat": number, "CG_PlaySoundWithHandle": sound_origin}, observe=SOUND, seeds=300),
    entity("CScr_PlayLoopSoundOnEntity", setup=sound, fakes={"Scr_GetFloat": number, "CG_PlaySoundWithHandle": sound_origin}, observe=SOUND, seeds=300),
    case("CScr_SetLoopState", setup=sound, fakes={"Scr_GetFloat": number, **COMMAND}, seeds=300),
    case("CScrCmd_IsDriving", setup=players, seeds=300),
    entity("CScrCmd_IsLocalClientDriver", 11, 12, 15),
    wheels("CScrCmd_GetWheelSurface", 11, 12, 15),
    wheels("CScrCmd_IsWheelSliding", 13, 14, 15),
    wheels("CScrCmd_IsWheelColliding", 13, 14, 15),
    case("CScr_Attach", seeds=300),
    entity("CScrCmd_MoveGravity", setup=moving, fakes={"Scr_GetVector": not_finite, "Scr_GetFloat": finite, "BG_EvaluateTrajectory": lambda mu: server.vector(mu)}, observe={"BG_EvaluateTrajectory": "qix"}, seeds=300),
    animated("CScr_ClearAnim"),
    animated("CScr_ClearAnimLimited"),
    animated("CScr_AnimGetChildAt", ends=("does not have an animtree",), fakes=arguments(ints=((0,), (0, 1, 2, 3, -1)))),
    animated("CScr_GetAnimTime", ends=()),
    animated("CScr_SetAnimTime", observe={"XAnimSetTime": "qif"}),
    case("CG_CheckMixerLight", args="p", ret="bool", kinds=(10, 10, 9)),
    case("CG_GetMixerLightSide", args="0", ask=(0x94,), fakes=arguments(ints=((-1, 0, 1, 2),))),
    case("CG_SetMixerLightIntensity", args="ppfb", setup=mixers),
    case("CG_CreateLightModelsAndFX", args="ppipi", setup=lambda w, rnd: (w.u64(POOL + 0x5018, ENTITIES), w.write(CLIENT_UI + 8, struct.pack("<i", rnd.choice((8, 9, 9, 9, 10))))),
         fakes={"CG_Spawn": lambda mu: ENTITIES + 0x400 * ENTITY_SIZE}),
    mixer("CScr_SetMixerLightModels"),
    mixer("CScr_SetMixerSpinModels", fakes=arguments(ints=((0, 1, 195),))),
    mixer("CScr_SetMixerLightBehavior"),
    mixer("CScr_SetMixerLightParam", fakes=arguments(ints=((0, 1, 2, -1), (-1, 0, 1, 16, 17), (5, 6)))),
    mixer("CScr_SetMixerParam", fakes=arguments(ints=((-1, 0, 1, 3, 4, 5), (5, 6)))),

    case("CScr_PlayFXOnTag", setup=dobjs, fakes=arguments(ints=(CLIENT, (0, 1, 2, 195, 196, 7))), ends=(NO_CLIENT, "invalid effect id")),
    case("CScr_Objective_OnEntity", fakes=arguments(ints=(CLIENT, (0, 1, 31, 32, -1), (0,), (0, 1), (0, 1), (0, 1)))),
    case("CScr_SetClientVolumetricFog", fakes={"Scr_GetFloat": number}, seeds=300),
    case("CScr_SwitchToClientVolumetricFog", fakes=arguments(ints=(CLIENT,))),
    case("CScr_SpawnDynEnt", seeds=300, fakes={"AnglesToAxis": axis, "AxisToQuat": quat, "DynEntCl_CreateEntityModel": dynent_made},
         observe={"AnglesToAxis": "xx", "AxisToQuat": "xx", "DynEntCl_CreateEntityModel": "qxxxxiq"}),
    case("CScr_flushGump", setup=gump_dvars, fakes={**arguments(ints=((0, 1, 11),)), "Dvar_SetVariant": gump_cleared}, observe={"Dvar_SetVariant": "qxi"},
         keep=("Dvar_StringToEnum",), calls={"Sys_GumpPrint": "v:sq"}),
    case("CScr_RegisterClientField", ask=(0x594, 0x596, 0x592), seeds=300, fakes={**arguments(ints=((0,), (0,), (0, 1, 9), (0, 1, 32, 33, -1, 5), (0,), (0,), (0, 1, 2), (0, 1, 2))),
         "BG_GetClientFieldSetFromSetName": lambda mu: made["rnd"].choice((-1, 0, 1, 2, 5, 7)), "BG_RegisterClientField": lambda mu: made["rnd"].choice((0, POOL + 0x8000, POOL + 0x8000))}),
    case("CScr_AddZombieBoxWeapon", setup=boxes, fakes={**arguments(ints=((0, 1, 2),)), "BG_GetWeaponForFullName": lambda mu: made["rnd"].choice((0, 0x105, 5, 9, 0x100))}),
    case("CScr_RopeGetPosition", setup=ropes, fakes={**arguments(ints=((0, 1, 2),), floats=((0.0,), (0.0, 0.5, 1.0, 1.5, -0.5, float("nan")))),
         "AddNode@cCurve": curve_kind, "GetPos@cCurve": curve_position}, observe={"AddNode@cCurve": "qx", "GetPos@cCurve": "qfx", "Build@cCurve": "q"},
         calls={"AddNode@cCurve": "v:qq", "Build@cCurve": "v:q", "GetPos@cCurve": "v:qfq"}),
    case("CScrCmd_ShellShock", setup=lambda w, rnd: config_strings(w, rnd, 0x7FB, 15), fakes={**arguments(ints=(CLIENT,)), "Scr_GetFloat": lambda mu: made["rnd"].choice((0.0, 1.0, 2.2505, 60.0, 60.001, -1.0, 1e30))}),
    entity("CScr_SetFlagAsAway", setup=slots, fakes=arguments(ints=(CLIENT, (0, 1)))),
]
for entry in next(c for c in CASES if c["name"] == "Scr_SetCustomDynEntFieldReadOnly")["inputs"]:
    entry["args"][1] = ("q", POOL + 0x40)
for entry in next(c for c in CASES if c["name"] == "CG_SetMixerLightIntensity")["inputs"]:
    entry["args"][:2] = [("q", MIXERS), ("q", MIXERS + 8)]
    entry["args"][2] = ("f", random.Random(repr(entry["args"])).choice((float("nan"), -1.0, 0.0, 0.29, 0.3, 1.0)))
for entry in next(c for c in CASES if c["name"] == "CG_CreateLightModelsAndFX")["inputs"]:
    entry["args"][1] = ("q", POOL + 0x5000)
for entry in next(c for c in CASES if c["name"] == "CG_CheckMixerLight")["inputs"]:
    entry["args"][0] = ("q", ENTITIES)
