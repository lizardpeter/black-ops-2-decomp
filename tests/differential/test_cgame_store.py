"""The client game's small functions (cgame/, cgame_mp/, DynEntity/, sound/, EffectsCore/), Store build.

Inputs are auto.py's with the client's state of test_cg_script_functions.py. Branches no input can reach: a second local
client, an entity's address compared with null, and CG_ShellShock_f's second argument missing (1400CF155: it asked for two).
"""
import random
import struct

from unicorn import x86_const as X

import test_cg_script_functions as client
import test_script_functions as server
from auto import POOL
from harness import OBJECTS, TLS_BLOCK
from test_bg_weapons_view_parts import sinf
from test_cg_draw_net_mp import floorf_import
from test_cg_script_functions import CG, CLIENT_UI, ENTITIES, ENTITY_SIZE, SNAPSHOT, case, client_entity, number
from test_script_functions import WEAPON, WEAPON_DEF, made, numbers, weapons

ALL = [CG + 0x4AAB8] + [ENTITIES + ENTITY_SIZE * i for i in (0, 1, 2, 3, 0x3FE)]
PS = 0x480A8  # cg_t.predictedPlayerState


def fixed(name, args, **more):
    """A case with these arguments, each a value or a function of the input's random numbers."""
    letters = "".join("f" if a == "f" else "i" for a in args)
    more["fakes"] = {"Com_Error": stop, **more.get("fakes", {})}
    out = case(name, args=letters, **more)
    for i, entry in enumerate(out["inputs"]):
        rnd = random.Random(f"{name} {i} fixed")
        entry["args"] = [("f", number_of(rnd)) if a == "f" else a(rnd) if callable(a) else a for a in args]
    return out


def stop(mu):
    """Com_Error, which doesn't return: the function has no result."""
    mu.reg_write(X.UC_X86_REG_RAX, 0)
    mu.reg_write(X.UC_X86_REG_XMM0, 0)
    made["machine"].end_call()


def number_of(rnd):
    return rnd.choice((0.0, 0.5, 1.0, 2.5, -1.0, 1000.0, float("nan")))


def one_of(*values):
    return lambda rnd: rnd.choice(values)


def weapon_state(w, rnd):
    weapons(w, rnd)
    w.write(CG + PS + 0x1D0, struct.pack("<i", rnd.choice((0, 0x15, 0x16, 0x1B, 0x1C, 0x18))))
    w.write(CG + PS + 0x1A4, struct.pack("<I", rnd.choice((0, 5, 0x105))))
    w.write(WEAPON_DEF + 0x963, bytes([rnd.randrange(2)]))
    w.write(CG + 0x83474, numbers(rnd, 8))
    w.write(CG + 0x6B75C, numbers(rnd, 16))


def missile(w, rnd):
    weapons(w, rnd)
    w.write(WEAPON_DEF + 0x9A4, struct.pack("<i", rnd.choice((6, 6, 6, 5))))
    w.write(CG + PS + 0x100, struct.pack("<I", rnd.choice((0, 0, 0x40000, 0x20000))))
    w.write(CG + PS + 0x1B8, struct.pack("<I", 0x105))
    w.write(CG + PS + 0x1E0, struct.pack("<f", rnd.choice((0.0, 0.49, 0.5, 0.94, 0.95, 1.0, float("nan")))))
    w.write(CG + PS + 0x474, struct.pack("<h", rnd.choice((0x3FF, 0x3FF, 5))))


HANDS = OBJECTS + 0x74000


def hands(w, rnd):
    w.u64(0x140D76838, HANDS)
    held = [rnd.choice((0, 5, 6, 0x105, 0x206)) for _ in range(15)]
    for i, weapon in enumerate(held):
        w.write(CG + PS + 0x248 + 0x1C * i, struct.pack("<I", weapon))
        w.write(CG + PS + 0x248 + 0x1C * i + 0x19, bytes([rnd.randrange(2)]))
        w.write(SNAPSHOT + 0x258 + 0x1C * i, struct.pack("<I", rnd.choice((0, 5, 6))))
    for i in range(16):
        w.write(HANDS + 0x40 * i, struct.pack("<QQQB", POOL + 8 * rnd.randrange(2), POOL + 0x40, POOL + 0x80, rnd.randrange(2)))
    w.u64(CG + 0x28, SNAPSHOT)
    w.u64(CG + 0x30, SNAPSHOT)
    w.write(SNAPSHOT + 0x204, struct.pack("<i", rnd.choice((0, -1, 1, 2, 2))))
    w.write(SNAPSHOT + 0x1B4, struct.pack("<I", rnd.choice((0, 5, 9))))
    client.config_strings(w, rnd, 0x437, 2)


def tween(w, rnd):
    w.write(CG + 0x649DC, numbers(rnd, 0x70))
    time, = struct.unpack("<i", bytes(w.m.mu.mem_read(CG + 0x4808C, 4)))
    w.write(CG + 0x649DC + 0x18, struct.pack("<f", rnd.choice((3.0, 4.0, 65.0, float("nan")))))
    w.write(CG + 0x649DC + 0x4C, struct.pack("<if", time - rnd.choice((0, 100, 5000)), rnd.choice((0.0, 500.0, 3000.0, 100000.0))))


def screen(w, rnd):
    for at in (0x4DBE0, 0x4E780):
        w.write(CG + at, numbers(rnd, 0x2C))
        w.write(CG + at + 0x24, struct.pack("<i", rnd.choice((0, 0, 7))))
    w.write(CG + 0x4DB48, struct.pack("<f", rnd.random()))
    w.write(0x143BFD278, struct.pack("<i", rnd.randrange(3)))
    dvars(w, rnd, 0x14266D498, 0x14266D4A0, 0x14266D4A8)
    at = POOL + 0x7800
    w.write(at + 0x20, struct.pack("<ff", rnd.random(), rnd.random()))
    w.u64(0x14266D4C0, 0 if rnd.random() < 0.2 else at)


def dvars(w, rnd, *pointers):
    for i, pointer in enumerate(pointers):
        kind = rnd.choice((2, 6, 8, 1, 7) if pointer in (0x14266D498, 0x1427E71D0) else (2, 6, 8))
        at = POOL + 0x7000 + 0x100 * i
        w.write(at, struct.pack("<QQiIi", 0, 0, 0, 0, kind))
        w.write(at + 0x20, struct.pack("<Q", at + 0x80) if kind == 8 else struct.pack("<f4x", rnd.choice((0.5, 30.0, 2.0))) if kind == 2 else
                struct.pack("<q", rnd.choice((1, 3, 720))))
        w.write(at + 0x80, rnd.choice((b"1.5", b"480", b"2")) + b"\0")
        w.u64(pointer, 0 if rnd.random() < 0.15 else at)


def view(w, rnd):
    dvars(w, rnd, 0x1427E71D0, 0x142161678, 0x142161688, 0x143C02480, 0x143C025F8)
    w.write(CG + PS + 0x84, bytes([rnd.randrange(2)]))
    w.write(CG + 0x4809C, bytes([rnd.randrange(2)]))
    w.write(CG + 0x6B824, struct.pack("<i", rnd.choice((0x3FF, 0, 1, 2, 3))))
    for ent in ALL:
        w.write(ent + 0x264, struct.pack("<I", rnd.choice((0, 0x80, 0xFF, 0x7F))))


def sounds(w, rnd):
    w.write(CG + 0x6B818, struct.pack("<i", rnd.randrange(2)))
    w.write(CG + PS + 0x18, struct.pack("<I", rnd.choice((0, 1, 2, 3))))
    for i in range(18):
        w.write(CG + 0x6B988 + 0x870 * i + 0x2C, struct.pack("<i", rnd.randrange(20)))
    for ent in ALL:
        w.write(ent + 0x2CC, struct.pack("<h", rnd.choice((1, 1, 14, 20, 21, 22, -1))))
        w.write(ent + 0x26C, struct.pack("<h", rnd.choice((0, 5, 31, 32, -1))))


def bolts(mu):
    made["bolt"] = made.get("bolt", -1) + 1
    return 0 if made["rnd"].random() < 0.2 else ENTITIES + ENTITY_SIZE * (0x400 + made["bolt"])


def vehicles(w, rnd):
    for i in range(3):
        at = client.VEHICLES + 0xE00 * i
        w.u64(at + 0x580, rnd.choice((0, POOL + 24 * made["words"][0] + 4, POOL + 24 * made["words"][3] + 4)))
        w.write(at + 0xC, struct.pack("<i", rnd.randrange(2)))
    w.u64(0x1428382C8, POOL + 0x40)
    w.write(COUNT, struct.pack("<i", rnd.choice((0, 1, 3, 32))))


COUNT = 0x14265D0A8  # bg_numVehicleDefs


def riders(w, rnd):
    vehicles(w, rnd)
    for ent in ALL:
        w.write(ent + 0x1F8, struct.pack("<I", rnd.choice((0x4000, 0x4000, 0x4000, 0, 0xFFFFBFFF))))
    client_entity(w, rnd, ENTITIES + ENTITY_SIZE * 0x6F, 0x6F, kinds=(14, 14, 12, 15, 1))
    w.write(ENTITIES + ENTITY_SIZE * 0x6F + 0x286, bytes([rnd.randrange(3)]))
    w.write(POOL + 0x8000 + 0x614, struct.pack("<i", rnd.choice((0x3FF, 0x6E, 0x6F, 0x6F, 0x6F, 0x6F))))


def items(w, rnd):
    count = rnd.choice((0, 1, 5))
    w.write(SNAPSHOT + 0x2A18, struct.pack("<i", count))
    for i in range(count):
        w.write(SNAPSHOT + 0x2A24 + 0xF8 * i, struct.pack("<i", rnd.randrange(4)))
    for ent in ALL:
        w.write(ent + 0x2CC, struct.pack("<h", rnd.choice((3, 3, 1, 4))))


ARGS, VALUES = OBJECTS + 0x78000, OBJECTS + 0x7D000


def command(w, rnd):
    """The console command's arguments: g_cmd_args by the thread's value 4."""
    w.write(TLS_BLOCK + 0xB0, struct.pack("<Q", VALUES))
    w.u64(VALUES + 0x20, ARGS)
    argc = rnd.choice((2, 2, 2, 1, 3))
    w.write(ARGS, struct.pack("<i", 1))
    w.write(ARGS + 0xA8 + 4, struct.pack("<i", argc))
    w.u64(ARGS + 0xC8 + 8, POOL + 0x100)
    w.u64(POOL + 0x100, POOL + 24 * made["words"][3] + 4)
    w.u64(POOL + 0x108, POOL + 24 * made["words"][4] + 4)
    w.write(SNAPSHOT + 0x14, struct.pack("<i", rnd.choice((6, 5, 0))))
    w.write(SNAPSHOT + 0x28, struct.pack("<I", rnd.choice((0, 4, 3))))


def constraints(w, rnd):
    w.u64(0x141EF88A8, POOL + 0x9000)
    for i in range(6):
        w.write(POOL + 0x9000 + 200 * i + 4, struct.pack("<i", rnd.choice((9, 9, 9, 8))))
        w.write(POOL + 0x9000 + 200 * i + 0xB4, struct.pack("<i", rnd.choice((-1, 0, 1, 2, 3))))
    w.write(POOL + 0x58, struct.pack("<4h", *(rnd.choice((0x1FF, 0, 1, 2, 3, 4, 5)) for _ in range(4))))


def dynent_lists(w, rnd):
    w.write(0x141EF8830, struct.pack("<H", 4))
    for i in range(2):
        w.u64(0x141EF8860 + 8 * i, POOL + 0x8000 + 0x200 * i)
        for n in range(6):
            w.write(POOL + 0x8000 + 0x200 * i + 0x18 * n, struct.pack("<QH", rnd.choice((0, POOL)), rnd.getrandbits(16)))


def events(w, rnd):
    w.write(CLIENT_UI, struct.pack("<iii", rnd.choice((0, 1, 1, 1)), 0, rnd.choice((10, 10, 10, 9))))


def queue(w, rnd):
    head = rnd.choice((0, 5, 1023))
    w.write(0x1424E6DB8 + 0x2000, struct.pack("<II", head, rnd.choice((head, (head + 1) % 1024, 3))))


def assist(w, rnd):
    w.write(0x1425A3308, struct.pack("<i", rnd.choice((0, 1, 2, 3))))
    w.write(0x142C64990, numbers(rnd, 0x100))
    w.write(0x142C64990 + 0x30, struct.pack("<I", rnd.choice((0, 0x100, 0x200, 0x300, 0xC00))))
    w.write(POOL + 0x24, struct.pack("<III", rnd.choice((0, 1 << 20, 1 << 19, 0xFFFFFFFF)), 0, 0))


def batch(w, rnd):
    w.u64(POOL + 0x34, POOL + 0x400)
    w.write(POOL + 0x408, struct.pack("<I", rnd.choice((0, 0x48, 0xD0, 0xD1, 0x200))))
    w.u64(POOL + 8, POOL + 0x600)
    for at in (0x40, 0x600):  # fx_add_mark's markViewmodel
        w.write(POOL + at + 0x34, bytes([rnd.randrange(2)]))


def with_sections():
    """EnterCriticalSection and LeaveCriticalSection: which one, in which order."""
    return {"kernel32.dll!EnterCriticalSection": (lambda m, mu: None, 1), "kernel32.dll!LeaveCriticalSection": (lambda m, mu: None, 1)}


def clock(m, mu):
    mu.reg_write(X.UC_X86_REG_RAX, 123456)


def dof(*pointers):
    return lambda w, rnd: dvars(w, rnd, *pointers)


SHAKES = 0x143BFB000


def shake(rnd):
    """One around now (cg.time is set to 10000), running, over or still to come."""
    return struct.pack("<i8f", 10000 - rnd.choice((0, 100, 400, 1000, -5)), rnd.choice((0.0, 0.3, 1.0, 2.0)), rnd.choice((400.0, 1000.0, 2000.0)),
                       rnd.choice((0.0, 50.0, 1000.0)), *(rnd.uniform(-100, 100) for _ in range(3)), rnd.choice((-1.0, 0.1, 0.5, 1.5)), rnd.random())


def shakes(w, rnd):
    w.write(CG + 0x4808C, struct.pack("<i", 10000))
    w.write(CG + 0x4D924, struct.pack("<3f", *(rnd.uniform(-100, 100) for _ in range(3))))
    w.write(CG + 0x6B714, struct.pack("<f", rnd.choice((0.0, 0.0, 0.4, 3.0))))
    w.write(CG + 0x649D0, struct.pack("<3f", *(rnd.uniform(-90, 90) for _ in range(3))))
    running = rnd.random() < 0.5
    for i in range(4):
        one = shake(rnd)
        if running:
            one = struct.pack("<i", 9900) + one[4:]
        w.write(SHAKES + 0x24 * i, one if rnd.random() < 0.8 else bytes(0x24))
    w.write(SHAKES + 0x90, struct.pack("<f", rnd.uniform(-3, 3)))
    w.write(POOL, shake(rnd))
    w.write(POOL + 0x100, struct.pack("<3f", *(rnd.uniform(-100, 100) for _ in range(3))))


def colour(w, rnd):
    w.write(POOL, struct.pack("<4f", *(rnd.choice((rnd.random(), rnd.uniform(-2, 2), k / 255, (k + 0.5) / 255, float("nan"), 1e20)) for k in (0, 17, 254, 255))))


def shock(w, rnd):
    command(w, rnd)
    w.u64(POOL + 0x108, POOL + 0x700)
    w.u64(POOL + 0x110, POOL + 0x720)
    w.write(POOL + 0x700, rnd.choice((b"2", b"0.0125", b"-1.5", b"", b"3.0005")) + b"\0")
    w.write(POOL + 0x720, b"default\0")
    w.write(CG + 0x4808C, struct.pack("<i", rnd.randrange(100000)))


def draw(m, mu):
    """rand()"""
    mu.reg_write(X.UC_X86_REG_RAX, made["rnd"].randrange(0x8000))


FLOOR = {"api-ms-win-crt-math-l1-1-0.dll!floorf": (floorf_import, 0)}  # the original has it inlined
SINES = {"api-ms-win-crt-math-l1-1-0.dll!sinf": (sinf, 0), "api-ms-win-crt-utility-l1-1-0.dll!rand": (draw, 0)}
KEEP = ("CG_UpdateCameraShake",)
STOPPED = {"Demo_IsTimeStopped": lambda mu: int(made["rnd"].random() < 0.1)}
P = ("q", POOL)
CLIENT = one_of(0)
CASES = [
    fixed("CG_IsInGuidedMissile", [("q", CG + PS)], setup=missile, seeds=300),
    fixed("CG_UpdateHandViewmodel_Internal", [0, one_of(0, 5, 6, 0x105, 0x206, 0x300), one_of(("q", POOL), ("q", POOL + 8))], setup=hands,
          observe={"ChangeViewmodelDobj": "iqiiqqqbxb"}, seeds=300),
    fixed("CG_UpdateWeaponAndHandViewmodels", [0], setup=hands),
    case("CG_NextWeapon_f", setup=weapon_state),
    case("CG_PrevWeapon_f", setup=weapon_state),
    fixed("CG_CycleWeapon", [0, one_of(0, 1)], setup=weapon_state, seeds=300),
    fixed("CG_SetEquippedOffHand", [0, one_of(0, 5, 0x105)], setup=weapon_state),
    fixed("CG_StartCameraTween", [0, "f"], setup=tween),
    case("CG_GetCornerDebugPrintScale_X", setup=view),
    fixed("CG_GetDefaultFovForView", [0], setup=view),
    fixed("CG_GetTurretKillcamHeightIncrease", [0], setup=view),
    fixed("CG_SndEntHandle", [0, one_of(0, 1, 2, 3, 0x3FE)], ret="int", setup=sounds),
    fixed("CG_InitScriptMover", [("q", ENTITIES)]),
    fixed("CG_InitBolt", [0], fakes={"CG_Spawn": bolts}),
    fixed("CG_Vehicle_RegisterMaterials", [0], setup=vehicles),
    *(fixed(n, [0, one_of(0, 1, 2, 3)], setup=riders, seeds=300, fakes={"ClientInfoForEntity": lambda mu: 0 if made["rnd"].random() < 0.1 else POOL + 0x8000})
      for n in ("CG_Vehicle_UsingVehicle", "CG_Vehicle_UsingRemoteControlVehicle")),
    fixed("CG_BuildItemList", [0, ("q", SNAPSHOT)], setup=items),
    *(case(n, setup=command) for n in ("CG_VoiceChat_f", "CG_TeamVoiceChat_f", "CG_PlayRumble_f")),
    *(fixed(n, [0, one_of(0, 1)], setup=screen, seeds=200) for n in ("CG_SetupFlameFX", "CG_SetupElectrifiedFX")),
    *(fixed(n, [0], setup=screen) for n in ("CG_ClearBurn", "CG_ClearElectrified")),
    fixed("CG_Blur", [0, one_of(0, 500), "f", one_of(0, 1), one_of(0, 1, 2)], setup=screen, imports={"winmm.dll!timeGetTime": (clock, 0)}),
    fixed("DynEntCl_TurnOffLight", [P], setup=constraints),
    fixed("DynEntCl_Enable", [one_of(0, 1, 5, 0x103, 0x104, 0x108), one_of(0, 1)], setup=dynent_lists,
          observe={"DynEntCl_Unlink": "hi"}),  # an unsigned short: the callee reads cx
    fixed("DynEntCl_EventNeedsProcessed", [one_of(0, 0, 1, -1), one_of(0, 1, 2, 3)], setup=events),
    fixed("SND_CommandPush", [P], setup=queue, imports=with_sections()),
    fixed("SND_FindAliasId", [one_of(b"mpl_kill_alert\0", b"\0", b"A\0", b"wpn_AK47 \0", 0)]),
    fixed("AimAssist_UpdateAdsLerp", [P], setup=assist),
    *(fixed(n, [P], setup=batch) for n in ("fx_draw_sprite_geoCallback", "fx_elemsetupCallback", "fx_add_markCallback")),
    *(fixed(n, ["f", P], setup=dof(*at)) for n, at in (
        ("CG_UpdateTurretKillCamDof", (0x143C025E8, 0x143BFC7A8, 0x143C025D8, 0x143C024D0, 0x143C024A0, 0x143C02550)),
        ("CG_UpdateHelicopterKillCamDof", (0x143C024A8, 0x143C025D0, 0x143C02610, 0x143BFD528, 0x143C024D8, 0x143C02568)),
        ("CG_UpdateScriptedKillCamDof", (0x143C025C8, 0x143C02620, 0x143C024F0, 0x143C02558, 0x143C02618, 0x143C024B8)),
        ("CG_UpdateDestructibleKillCamDof", (0x143C02530, 0x143C02540, 0x143C025A0, 0x143BFDBB8, 0x143C02628, 0x143C02508)))),
    fixed("CG_UpdateCameraShake", [("q", CG), P], ret="int", setup=shakes, fakes=STOPPED, seeds=300),
    fixed("CG_StartShakeCamera", [0, "f", one_of(1, 200, 1000), ("q", POOL + 0x100), "f"], setup=shakes, keep=KEEP, fakes=STOPPED, seeds=300),
    fixed("CG_ShakeCamera", [0], setup=shakes, keep=KEEP, imports=SINES, fakes=STOPPED, seeds=300),
    case("CG_ShellShock_f", setup=shock, imports=FLOOR, fakes={"BG_LoadShellShockDvars": lambda mu: made["rnd"].randrange(2)}),
    fixed("Byte4PackRgba", [P, ("q", POOL + 0x40)], setup=colour, imports=FLOOR, seeds=300),
    fixed("CG_SetClientDvarFromServer", [("q", CG), one_of(*range(-1, 16)), one_of(b"1\0", b"menu_team\0", b"\0", b"x" * 0x120 + b"\0", b"y" * 0x410 + b"\0", 0)],
          seeds=300),
]
