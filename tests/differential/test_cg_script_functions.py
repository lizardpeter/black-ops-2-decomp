"""The client scripts' commands (cgame/cg_scr_main.cpp, cgame_mp/cg_scr_main_mp.cpp), Store build.

As test_script_functions.py, whose made-up parts these use, with the client's state in place of the server's: a cg_t, the
client's entities (some of the server's numbers and some of the client's own, from 1024 on), the models and effects it has,
and the script VM's second instance.

Branches no input can reach: a second local client (MAX_LOCAL_CLIENTS is 1: the local client loops end after one), cgArray
null after it was read through (CG_GetLocalClientFromEntity in GetCamPos and GetCamAngles), an entity's address compared
with null.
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
        w.write(STACK + 8 * i, struct.pack("<ii", rnd.choice((0, 1, 2, 2, 6, 7, 7, 4)), rnd.randrange(200)))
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


def case(name, setup=None, seeds=150, fakes=None, observe=None, imports=None, kinds=None, ends=(), ask=(), **more):
    def both(w, rnd):
        made.clear()
        made["rnd"], made["machine"] = random.Random(f"{name} {rnd.random()} results"), w.m
        world(w, rnd, kinds)
        made["ask"] = [0x100 + (o >> 1) for o in ask] or made["consts"][:8]
        if setup:
            setup(w, rnd)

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

CASES = [
    field("CScr_ReadOnly"),
    field("VehicleCScr_GetVehicleDefField", 12, 13, 15, 11),
    field("CScr_GetVehicleClass", 12, 13, 15, 11),
    field("CScr_GetIsDog", 16, 18, 17),
    field("CScr_GetIsBigDog", 16, 18, 17),
    case("CScr_RandomIntRange"),
    case("CScr_RandomFloatRange"),
    case("CScr_AnimateUI", fakes=arguments(ints=((0,), (0,), (0,), (0,), (0, 1, 500, -1)))),
    *(sound_commands(n) for n in ("CScr_SetSoundVolume", "CScr_SetSoundPitch", "CScr_SetSoundVolumeRate", "CScr_SetSoundPitchRate")),
    entity("CScrCmd_GetMaxSpeed", 11, 12, 15),
    entity("CScrCmd_GetThrottle", 11, 12, 15),
    entity("CScrCmd_GetBrake", 11, 12, 15),
    entity("CScrCmd_GetSteering", 11, 12, 15, ends=("PHYSICS vehicle.",)),
    entity("CScrCmd_GetLocalClientDriver", 11, 12, 15),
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
    case("CScrCmd_GetLocalClientNumber"),
    case("CScr_SetFakeEntOrg", setup=fake_entities, ends=(NO_CLIENT,), fakes=arguments(ints=((0, 0, 0, 0, 1, -1), (0, 1, 2, 3, 0x20)))),

    case("CPlayerCmd_HasPerk", args="i", ranges={0: (0, 20)}, fakes={**arguments(ints=((0, 0, 1, -1),)), "BG_GetPerkIndexForName": lambda mu: made["rnd"].choice((0, 5, 0x3E, 0x3F))}),
    entity("CScr_GetVehicleHealth", 14, 13, 15),
    entity("CScr_GetHeliDamageState", 12, 12, 13),
    entity("CScr_GetAnimState", 16, 18, 17, setup=anim_states),
    entity("CScr_GetAnimStateCategory", 16, 18, 17, setup=anim_states),
    case("CScr_PlayViewmodelFX", fakes=arguments(ints=((0, 0, 0, 1, -1), (0, 1, 5, 195)))),
    case("CScr_SetRimIntensity", fakes=arguments(ints=((0, 0, 0, 1, 2, -1),))),
    case("CScr_SetGenericSceneValue", fakes=arguments(ints=((0, 0, 0, 0, 0, 0, 0, 1, 2, -1), tuple(range(-1, 17)))), seeds=300),
    case("Scr_SetCustomDynEntFieldReadOnly", args="i0", setup=None),
    case("CScr_GetDynEnt", setup=dynents, seeds=300),
    case("CScr_SetDynEntEnabled"),
    case("CScr_loadGump", setup=gumps, fakes=arguments(ints=((0, 1, 11),)), calls={"Sys_GumpPrint": "v:sqq"}),
    case("CScr_useAlternateReviveIcon"),
    entity("CScr_GetStance", 1, 1, 5, 6),
    *(case(n) for n in ("CScr_UseAlternateAimParams", "CScr_ClearAlternateAimParams", "CScr_EquipFlashlight", "CScr_RemoveFlashlight")),
    case("CScr_IsExtraCam", ends=("out of range",), fakes=arguments(ints=((0, 1, 2, 3, 4, -1),))),
]
for entry in next(c for c in CASES if c["name"] == "Scr_SetCustomDynEntFieldReadOnly")["inputs"]:
    entry["args"][1] = ("q", POOL + 0x40)
