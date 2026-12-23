"""bgame/bg_weapons*.cpp, Store MP: which weapon the hands show and the ammunition counts under, the burst and trigger
tests, the crawl, and the loading of the penetration table, the flame tables and the weapon tables.

world() builds a weapon table for every input: eight weapon variants shared by the 256 entries, each with its
definition, up to 63 attachments and attachment uniques (some slots empty), and a player who holds fifteen of those
weapons. What the functions call is made up by auto(); the fakes here return weapons the player holds as often as not,
so that the searches of the held weapons end in every way.
"""
import functools
import random
import struct

from auto import POOL, auto
from test_bg_pmove import IMPORTS

# the addresses below are Store MP's; Zombies' and Campaign's are shown to be the same code (tools/match/twins.py)
auto = functools.partial(auto, builds=["t6mp_msstore"])

PS, PM, DVARS, TEXT = POOL, POOL + 0x4000, POOL + 0x6000, POOL + 0x8000
VARIANTS, DEFS, ATTACHMENTS, UNIQUES, LISTS = (POOL + 0x10000 + k for k in (0, 0x2000, 0xA000, 0xB000, 0xC000))
TABLE, DEFAULT_ATTACHMENT = 0x14265D3B0, 0x14265DBB0
BOOL_DVARS = (0x14265CAF8, 0x14265C978, 0x14265CDA8)
FLOAT_DVARS = (0x14265C9D0, 0x14265CB98, 0x14265CC28)
state = {}


def i32(*x):
    return struct.pack(f"<{len(x)}I", *(v & 0xFFFFFFFF for v in x))


def f32(*x):
    return struct.pack(f"<{len(x)}f", *x)


def weapon(rnd):
    """A weapon value: a variant and up to three attachments, now and then without the one or the other."""
    slots = [rnd.choice((0, 1, 2, 3, 63)) for _ in range(3)]
    return rnd.choice((0, 1, 2, 3, 4, 5, 6, 7, 7, 200)) | slots[0] << 8 | slots[1] << 14 | slots[2] << 20 if rnd.random() < 0.9 \
        else rnd.choice((0, 0x100, 3))


def world(w, rnd):
    state.update(w=w, rnd=random.Random(rnd.random()), n=0)
    flag = lambda p=0.3: 1 if rnd.random() < p else 0
    for k in range(6):
        at = ATTACHMENTS + 0x200 * k
        w.write(at, bytes(0x128))
        w.write(at + 0x10, i32(rnd.choice((0x18, 0x17, 0x19, 3, 5, 0))))
        w.write(at + 0x29, bytes([flag()]))
        w.write(at + 0x38, bytes([flag(), flag()]))
        w.write(at + 0xF0, f32(rnd.choice((1.0, 1.5, 0.5, 0.0, 2.0, 0.333))) + i32(rnd.choice((0, 5, 40))))
        w.write(at + 0x104, i32(rnd.getrandbits(32), rnd.getrandbits(32)))
        w.write(UNIQUES + 0x280 * k, bytes(0x250))
        w.write(UNIQUES + 0x280 * k + 0x30, i32(rnd.choice((0, 0, 3, 0x1FE))))
    for k in range(8):
        variant, at, slots = VARIANTS + 0x400 * k, DEFS + 0x1000 * k, LISTS + 0x400 * k
        w.write(variant, bytes(0x328))
        w.u64(variant, TEXT + 0x40 * k)
        w.write(TEXT + 0x40 * k, b"weapon%d_mp\0" % k)
        # a charge-shot variant points at one before it
        w.write(variant + 0x8, i32(-rnd.randrange(k) if k > 1 and rnd.random() < 0.6 else rnd.randrange(3)))
        w.u64(variant + 0x10, at)
        w.u64(variant + 0x30, slots)
        w.u64(variant + 0x38, slots + 0x200)
        w.write(variant + 0x210, bytes([flag()]))
        w.write(variant + 0x214, i32(rnd.choice((-3, 0, 1, 2, 7, 30, 31, 200, 0x7FFFFFFF))))
        w.write(variant + 0x294, i32(rnd.getrandbits(32), rnd.getrandbits(32)))
        w.write(slots, struct.pack("<128Q", *(0 if rnd.random() < 0.2 else ATTACHMENTS + 0x200 * rnd.randrange(6) for _ in range(64)),
                                   *(0 if rnd.random() < 0.25 else UNIQUES + 0x280 * rnd.randrange(6) for _ in range(64))))
        w.write(at, bytes(0xC40))
        w.write(at + 0x30, i32(rnd.randrange(3), rnd.choice((0, 1, 1, 2, 5, 6, 6, 7))))
        w.write(at + 0x44, i32(rnd.choice((0, 1, 2, 3, 3, 3, 4, 5, 5))))
        w.write(at + 0x590, bytes([flag()]))
        w.write(at + 0x6E8, i32(rnd.randrange(1, 900), rnd.randrange(1, 900)))
        w.write(at + 0x72C, i32(rnd.randrange(5)))
        w.write(at + 0x804, bytes([flag(0.6)]))
        w.write(at + 0x81E, bytes([flag(0.2), flag()]))
        w.write(at + 0x82D, bytes([flag(0.2)]))
        w.write(at + 0x858, i32(rnd.choice((0, 2, 0x105))))
        w.write(at + 0x86C, i32(rnd.choice((0, 5))))
        w.write(at + 0x95D, bytes([flag(0.5)]))
        w.write(at + 0x962, bytes([flag()]))
        w.write(at + 0x974, bytes([flag(0.2)]))
    w.write(TABLE, b"".join(struct.pack("<Q", VARIANTS + 0x400 * (k % 8)) for k in range(256)))
    for k, va in enumerate(BOOL_DVARS):
        at = DVARS + 0x80 * k
        w.u64(va, at if rnd.random() < 0.85 else 0)
        if rnd.random() < 0.7:
            w.write(at + 0x18, i32(1, 0, rnd.randrange(2)))
        else:
            w.write(at + 0x18, i32(8, 0))
            w.u64(at + 0x20, TEXT + rnd.choice((0x300, 0x308)))
    w.write(TEXT + 0x300, b"0\0\0\0\0\0\0\0" + b"1\0")
    for k, va in enumerate(FLOAT_DVARS, 4):
        at = DVARS + 0x80 * k
        w.u64(va, at if rnd.random() < 0.85 else 0)
        kind = rnd.choice((2, 2, 2, 6, 8))
        w.write(at + 0x18, i32(kind, 0))
        if kind == 8:
            w.u64(at + 0x20, TEXT + 0x320)
            w.write(TEXT + 0x320, b"0.75\0")
        else:
            value = rnd.choice(((0.0, 0.075, 1.0, 350.0, 900.0, -1.0) if k < 6 else (0.0, 1.0, 1.0, 1.35, -2.0)))
            w.write(at + 0x20, f32(value) if kind == 2 else i32(rnd.randrange(3)))
    # the player
    held = [weapon(rnd) for _ in range(15)]
    current = rnd.choice(held + [weapon(rnd)] * 5)
    state["weapons"] = held * 2 + [weapon(rnd) for _ in range(10)] + [0]
    w.write(PS, bytes(0x2A08))
    w.write(PS + 4, i32(rnd.choice((0, 0, 1, 9, 10, 11))))
    flags = sum(bit for bit in (2, 0x400, 0x800, 0x40000, 0x4000000, 0x100000000) if rnd.random() < 0.3)
    w.write(PS + 0x10, struct.pack("<Q", flags))
    w.write(PS + 0x4C, i32(11, 22, 33, 44))
    w.write(PS + 0x71, bytes([flag(0.4)]))
    w.write(PS + 0xFC, i32(rnd.choice((0x4000, 0x4000, 0x7FFFBFFF, 0xFFFFFFFF))))
    w.write(PS + 0x1A4, i32(weapon(rnd)))
    w.write(PS + 0x1B8, i32(current))
    w.write(PS + 0x1C0, i32(rnd.choice(held)))
    w.write(PS + 0x1CC, i32(weapon(rnd)))
    w.write(PS + 0x1D0, i32(rnd.choice((0, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x1D, 0x1E)), 0))
    w.write(PS + 0x1D8, i32(rnd.choice((0, 0, 1, 2, 3, 4, 5, 40)), rnd.choice((0, 0, 1, 2, 3, 4, 5, 40))))
    for k in range(15):
        w.write(PS + 0x248 + 0x1C * k, i32(held[k]))
        w.write(PS + 0x248 + 0x1C * k + 0x15, bytes([1]))
        w.write(PS + 0x3EC + 4 * k, i32(rnd.choice((0, 0, 30))))
        w.write(PS + 0x428 + 4 * k, i32(rnd.choice((0, 0, 7))))
    w.write(PS + 0x478, i32(rnd.choice((-1, 0, 4, 5, 6))))
    w.write(PS + 0x4E8, i32(77, rnd.choice((0, 1, 2, 3, 9, 0xFFFFFFFF)), 5))
    w.write(PS + 0x580, i32(*(rnd.choice((0, 0x400, 5, 0x405)) for _ in range(2))))
    # the command
    w.write(PM, bytes(0x15D0))
    w.u64(PM, PS)
    w.write(PM + 0xC, i32(rnd.choice((0, 0x80000000, 0x80, 0x80000080, 0x7FFFFF7F, 0xFFFFFFFF)), 0))
    w.write(PM + 0x20, i32(rnd.choice([current] * 5 + held)))
    w.write(PM + 0x42, struct.pack("<H", rnd.choice((0, 1, 3))))


def place(case, arguments):
    """The case with those arguments: {number: value, or what gives one from (input's number, random numbers)}."""
    for i, inp in enumerate(case["inputs"]):
        rnd = random.Random(f"{case['name']} {i}")
        for k, v in arguments.items():
            inp["args"][k] = v(i, rnd) if callable(v) else ("q", v)
    return case


pick = lambda mu: state["rnd"].choice(state["weapons"])
truth = lambda mu: state["rnd"].randrange(2)
fire_type = lambda mu: state["rnd"].choice((0, 1, 2, 3, 4, 5, 6, 6, 7, 8, 8, 9, 10))
small = lambda mu: state["rnd"].choice((0, 0, 1, 2, 5, 40))
any_weapon = lambda i, rnd: weapon(rnd)
FAKES = {"BG_GetDualWieldWeapon": pick, "BG_GetAltWeapon": pick, "BG_GetWeaponForAmmoClip": pick, "BG_GetWeaponForAmmoPool": pick,
         "BG_GetFireType": fire_type, "BG_IsDualWield": truth, "BG_GetClipSize": small, "PM_WeaponAmmoAvailable": small,
         "BG_IsAltSwitch": truth, "BG_IsAltWeaponDisableSwitching": truth}


def limit(mu):
    """ShotLimitReached answers for the gun that runs: its answer, and which gun that was, show."""
    left = mu.mem_read(PS + 0x71, 1)[0]
    state["w"].m.program_write(POOL + 0xE000 + state["n"], bytes([1 + left]))
    state["n"] += 1
    return state["rnd"].randrange(2)


FAKES["ShotLimitReached"] = limit
STRNCMP = "api-ms-win-crt-string-l1-1-0.dll!strncmp"


def strncmp(m, mu):
    n = m._arg(mu, 2, "i") & 0xFFFFFFFF
    a, b = (m.read_cstr(m._arg(mu, i, "q"))[:n] for i in range(2))
    mu.reg_write(state["RAX"], ((a > b) - (a < b)) & 0xFFFFFFFFFFFFFFFF)


from unicorn.x86_const import UC_X86_REG_RAX, UC_X86_REG_RDX  # noqa: E402

state["RAX"] = UC_X86_REG_RAX


def case(name, arguments, seeds=400, setup=world, inlined=(), **kw):
    fakes = {k: v for k, v in FAKES.items() if k != name and k not in inlined}  # never the function under test
    return place(auto(name, setup=setup, seeds=seeds, fakes=dict(fakes, **kw.pop("fakes", {})), imports=kw.pop("imports", IMPORTS), **kw),
                 arguments)


# bg_weapons.cpp

button = lambda mu: state["rnd"].choice((0, 0, 24, 24, 31, 32, 63))
CASES = [
    case("BG_WeaponUsedOnVehicle", {0: lambda i, rnd: rnd.choice((0x4000, 0xFFFFFFFF, 0, 0xFFFFBFFF, 0x2000))}, seeds=60),
    case("BG_UsingVehicleWeapon", {0: lambda i, rnd: ("q", PS if i % 6 else 0)}),
    case("BG_GetViewmodelWeaponIndex", {0: PS}, fakes={"BG_IsUseAsMeleeWeapon": truth}),
    case("BG_IsUseAsMeleeWeapon", {0: any_weapon}),
    case("BG_GetChargeShotWeaponCenterSpeed", {0: PS, 1: any_weapon},
         fakes={"BG_GetADSViewKickCenterSpeed": lambda mu: state["rnd"].choice((0.0, 1600.0, 2500.0, 300.0))}),
    case("BG_IsAltSwitch", {0: PS, 1: any_weapon, 2: any_weapon}),
    case("PM_GetWeaponFireButton", {0: any_weapon, 1: PM}),
    case("PM_Weapon_FinishRechamber", {0: PS}),
    case("ShotLimitReached", {0: PS, 1: any_weapon}, seeds=600),
    case("BurstFirePending", {0: PS}, seeds=600),
    case("PM_Weapon_BurstFireWaitingForTriggerRelease",
         {0: PM, 1: lambda i, rnd: ("q", DEFS + 0x1000 * rnd.randrange(8)), 2: any_weapon,
          3: lambda i, rnd: rnd.choice((0, 6, 6, 8, 0x15, 0x16, 0x1D, 0x1E, 0x3A, 0x3B, 0x3F, 0x40))},
         seeds=900, fakes={"PM_GetWeaponFireButton": button}),
    case("PM_Weapon_IsHoldingGrenade", {0: PM}, seeds=600),
    case("Crawl_State_Out", {0: PS, 1: lambda i, rnd: rnd.randrange(3)}, seeds=600, inlined=("PM_WeaponAmmoAvailable",)),
]


def offhand(w, rnd):
    world(w, rnd)
    for k in range(8):
        at = DEFS + 0x1000 * k
        w.write(at + 0x34, i32(rnd.choice((1, 1, 6, 2))))
        w.write(at + 0x7C, i32(rnd.choice((1, 2, 2, 3))))
        w.write(at + 0x962, bytes([rnd.randrange(2), rnd.randrange(2)]))
        w.write(at + 0x978, bytes([rnd.random() < 0.2]))
        w.write(at + 0x5E0, i32(rnd.randrange(1, 900)))
        w.write(at + 0x690, i32(rnd.randrange(1, 900), rnd.randrange(1, 900)))
        w.write(at + 0x6D4, i32(rnd.randrange(1, 900)))
    if rnd.random() < 0.1:
        w.write(PS + 0x1B8, i32(0x300))  # attachments of no weapon
    w.write(PS + 0xC, i32(0xFFFFFFFF))
    w.write(PS + 0x64, i32(5, 6))
    w.write(PS + 0x158, struct.pack("<h", rnd.choice((0, 1, 2, 3, 6, 254, 255, 256, -1))))
    bits = lambda some: i32(sum(bit for bit in some[0] if rnd.random() < 0.3), sum(bit for bit in some[1] if rnd.random() < 0.3))
    w.write(PM + 0xC, bits(((0x10000, 0x20000, 0x20000, 1, 2, 0x40000), (0x4000, 0x80000000, 0x40000000, 0x20000000))))
    w.write(PM + 0x48, bits(((0x10000, 0x20000, 0x8000, 0x40000), (0x30000,))))
    w.write(PM + 0x264, i32(rnd.randrange(2)))


def prone(w, rnd):
    world(w, rnd)
    other = (0, 9, 0xA, 0x29, 0x30, 0x34, 0x3A, 0x41, -1)
    crawl = (0x3B, 0x3C, 0x3D, 0x3F, 0x40)
    any_state = rnd.randrange(-1, 0x44)
    w.write(PS + 0x1D0, i32(rnd.choice(crawl + other) if rnd.random() < 0.85 else any_state,
                            rnd.choice((0, 0x3B)) if rnd.random() < 0.9 else rnd.randrange(-1, 0x44)))
    w.write(PS + 0x71, bytes([rnd.random() < 0.05]))
    w.write(PS + 0xC, i32(rnd.choice((0, 0, 1, 1, 0xFFDFFFFF, 0xFFDFFFFE, 0x200001))))
    w.write(PS + 0x5B8, i32(rnd.choice((0, 1, 2, 3, 3, 4, 0))))
    w.write(PM + 0x20, i32(rnd.choice((0x101, 1, 5, 7, 7, 7, 0x100))))
    w.write(PM + 0x2C, rnd.choice((b"\0\0", b"\x7f\0", b"\0\x81", b"\x01\x01")))


def can_move(mu):
    """Dtp_CanMove may end a dive and with it the prone flag."""
    if state["rnd"].random() < 0.3:
        state["w"].m.program_write(PS + 0xC, i32(state["rnd"].randrange(2)))
    return state["rnd"].randrange(2)


CASES += [
    case("PM_Weapon_OffHandStart", {0: PM, 1: POOL + 0x5800}, setup=offhand, seeds=1000, fakes={"PM_WeaponAllowPlant": lambda mu: state["rnd"].random() < 0.8},
         observe={"Cbuf_AddText": "is"}),
    case("PM_Weapon_OffHand_HoldUse", {0: PM, 1: POOL + 0x5800}, setup=offhand, seeds=60),
    case("PM_Weapon_OffHandEnd", {0: PS}, setup=offhand, inlined=("PM_WeaponAmmoAvailable",)),
    case("Crawl_State_In", {0: PS}, setup=offhand, inlined=("PM_WeaponAmmoAvailable",)),
    case("PM_Weapon_CheckForProne", {0: PM}, setup=prone, seeds=2500, fakes={"PM_Weapon_ShouldBeFiring": truth, "Dtp_CanMove": can_move}),
]


# what is loaded by name

def error(mu):
    """Com_Error: it never returns, but what stands after a call shows as well when it does. Not after a null file."""
    if state.get("null") or state["rnd"].random() < 0.5:
        state["w"].m.end_call()
    return 0


def info(w, rnd):
    world(w, rnd)
    state["null"] = False
    w.write(0x1443B1F44, bytes([1 if rnd.random() < 0.1 else 0]))


def info_file(mu):
    rnd, m = state["rnd"], state["w"].m
    text = rnd.choice(("BULLET_PEN_TABLE\\small_bark\\4", "BULLET_PEN_TABLE\\small_bark\\4", "BULLET_PEN_TABLE", "BULLET_PEN_TABLX\\a",
                       "BULLET", "", "BULLET_PEN_TABLE\\a\\\"4\"", "BULLET_PEN_TABLE\\a;b", "BULLET_PEN_TABLE;\""))
    if rnd.random() < 0.15:
        state["null"] = True
        return 0
    m.program_write(TEXT + 0x400, struct.pack("<QQQ", 0, len(text), TEXT + 0x480) + b"\0" * 0x68 + text.encode() + b"\0" * 0x40)
    return TEXT + 0x400


def ranges(w, rnd):
    world(w, rnd)
    nan = float("nan")
    values = [rnd.choice((0.0, -1.0, 100.0, 750.0, nan, 1e-3)), *(rnd.choice((0.0, 5e-4, 1e-3, -2.0, 50.0, 100.0, 800.0, 1e6, nan)) for _ in range(4)),
              rnd.choice((0.0, -3.0, 2000.0, nan))]
    for k in range(8):
        w.write(DEFS + 0x1000 * k + 0x5AC, f32(*values))


def flame_tables(w, rnd):
    world(w, rnd)
    w.write(0x14265DBBC, i32(rnd.choice((0, 1, 3, 8))))
    for k in range(8):
        at = DVARS + 0x400 + 0x20 * k
        w.write(at, rnd.choice((b"flame_a", b"FLAME_B", b"flame_c", b"")) + b"\0")
        w.u64(POOL + 0xA000 + 0x220 * k + 0x1B0, at)
        w.u64(0x14265DFC0 + 8 * k, POOL + 0xA000 + 0x220 * k)


FILE = POOL + 0xE100  # the buffer weapon files are read into


def weapon_file(w, rnd):
    world(w, rnd)
    body = rnd.choice((b"\\displayName\\M16", b"", b"\\a\\\"b\"", b"\\a\\b;c", b"\\x\\y"))
    state["file"] = rnd.choice((b"WEAPONFILE",) * 5 + (b"WEAPONFILX", b"MODELFILE\0", b"")) + body
    state["size"] = rnd.choice((len(state["file"]), len(state["file"]), 0x5009, 0x500A, 0x5100, -1, 0x4000)) if state["file"][10:] else 10
    state["handle"] = rnd.choice((1, 3, 64)) if state["size"] >= 0 or rnd.random() < 0.5 else 0
    state["at"] = 0
    w.write(0x142155E08, i32(0))
    for h in (0, state["handle"]):
        w.write(0x142158F40 + 0x130 * h, b"\x55" * 0x130)


def open_file(mu):
    state["w"].m.program_write(mu.reg_read(UC_X86_REG_RDX), struct.pack("<Q", state["handle"]))
    return state["size"]


def read_file(mu):
    m = state["w"].m
    to, n = m._arg(mu, 0, "q"), m._arg(mu, 1, "i") & 0xFFFFFFFF
    data = state["file"][state["at"]:state["at"] + n]
    state["at"] += n
    m.program_write(to, data)
    return len(data)


variant_or_null = lambda mu: 0 if state["rnd"].random() < 0.5 else VARIANTS + 0x400 * state["rnd"].randrange(8)
# BG_LoadWeaponVariantDefInternal: the Store's does not read its first argument, the folder, and its caller leaves it unset
CASES += [
    case("BG_LoadPenetrationDepthTable", {}, setup=info, seeds=200, imports={**IMPORTS, STRNCMP: (strncmp, 3)},
         fakes={"DB_FindXAssetHeader": info_file, "Com_Error": error},
         observe={"DB_FindXAssetHeader": "isbi", "Com_Error": "isss", "BG_ParsePenetrationDepthTable": "sqs"}),
    case("BG_LoadWeaponVariantDef_LoadObj", {}, seeds=100, strings=("", "ak47_mp", "defaultweapon_mp"),
         fakes={"BG_LoadWeaponVariantDefInternal": variant_or_null, "Com_Error": lambda mu: 0},
         observe={"BG_LoadWeaponVariantDefInternal": "xss", "Com_Error": "is", "SetConfigString": "qs"}),
    case("BG_CheckWeaponDamageRanges", {0: VARIANTS + 0x400}, setup=ranges, fakes={"Com_Error": error}, observe={"Com_Error": "iss"}),
    case("SetConfigString", {0: POOL + 0xC000}, seeds=40, strings=("", "a", "weapon_mp", "x" * 300),
         fakes={"Hunk_AllocLowAlign": lambda mu: POOL + 0xD000}),
    case("BG_GetFlameTable", {}, setup=flame_tables, seeds=200, strings=("flame_a", "Flame_b", "none", "")),
    # the handle's address is the caller's stack
    case("BG_LoadWeaponFile", {1: FILE}, setup=weapon_file, seeds=300, strings=("weapons/mp/m16_mp",), imports={**IMPORTS, STRNCMP: (strncmp, 3)},
         fakes={"FS_GetCurrentThread": lambda mu: state["rnd"].choice((0, 1, 2, 3, 4, 6)), "FS_FOpenFileReadForThread": open_file,
                "FS_Read": read_file},
         observe={"FS_FOpenFileReadForThread": "sxi"}),
    case("BG_LoadDefaultWeaponVariantDef", {}, seeds=4, observe={"DB_FindXAssetHeader": "isbi"}),
    case("BG_ClearWeaponDef", {}, seeds=40, calls={"Set@WeaponVariantDefHash": "v:qi"},
         fakes={"BG_LoadDefaultWeaponVariantDef": lambda mu: VARIANTS + 0x400 * state["rnd"].randrange(8)}),
]

# bg_weapons_ammo.cpp, bg_weapons_util.cpp
CASES += [case(name, {0: any_weapon}, seeds=n, keep=keep) for name, n, keep in (
    ("BG_GetWeaponForAmmoClip", 500, ()), ("BG_GetWeaponForAmmoPool", 500, ()), ("BG_GetClipSize", 600, ()),
    ("BG_IsDualWield", 400, ()), ("BG_GetDualWieldWeapon", 400, ()), ("BG_IsAltWeaponDisableSwitching", 400, ()))]
CASES += [case("PM_WeaponAmmoAvailable", {0: PS}), case("BG_GetPerks", {0: any_weapon, 1: POOL + 0xC000})]
