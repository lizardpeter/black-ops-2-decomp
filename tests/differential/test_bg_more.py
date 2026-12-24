"""bgame/, Store MP: small functions of the weapons, the perks, the movement and the animations."""
import struct

from unicorn import x86_const as X

import test_bg_unlockables as U
import test_bg_weapons_util as W
from harness import OBJECTS, TLS_BLOCK
from test_bg_unlockables import S, log, put, reg
from test_live_stats_store import R8, R9, RCX, RDX, also, dvars, returns, stat

PS, PM, BGS, SCRIPT, COMMAND, ITEM, RAND, PARSE, NAMES = (OBJECTS + o for o in (0x20000, 0x23000, 0x24000, 0x26000, 0x25000, 0x25100, 0x25800, 0x100000, 0x25900))
ANIMS = OBJECTS + 0x110000
CG_ARRAY = 0x140E53A20
SESSION, DEMO, HASHES, SORTED, LAST, PERKS = 0x143ED9A14, 0x1425A3308, 0x1443C22C0, 0x1443B1F45, 0x14265D0AC, 0x1443B1FF0
NONE = {"stats": False}
some = lambda *values: lambda mu: S["rnd"].choice(values)
DEF_OF, VARIANT_OF, ATT_OF, UNIQUE_OF = (o[True][0] for o in (W.DEF, W.VARIANT, W.ATT, W.UNIQUE))
hash33 = lambda s, h=0x1505: h if not s else hash33(s[1:], (h * 33 + s[0]) & 0xFFFFFFFF)
CONVERT, UTILITY, STRING = (f"api-ms-win-crt-{n}-l1-1-0.dll!" for n in ("convert", "utility", "string"))


def weapons(w, rnd):
    """test_bg_weapons_util's table, with the fields these getters read"""
    W.world(rnd.random())(w)
    for v in range(1, 4):
        at = OBJECTS + 0x10000 + v * 0x4000
        w.u8(at + 0x1000 + DEF_OF["laserSight"], rnd.random() < 0.2)
        w.u32(at + 0x1000 + DEF_OF["overlayReticle"], rnd.randrange(5))
        w.f32(at + 0x1000 + DEF_OF["moveSpeedScale"], rnd.choice((0.8, 1.0, 1.1, 1.25)))
        w.write(at + VARIANT_OF["perks"], struct.pack("<II", rnd.getrandbits(32) & rnd.getrandbits(32) & rnd.getrandbits(32), rnd.getrandbits(32) & rnd.getrandbits(32) & rnd.getrandbits(32)))
        for k in range(4):
            w.u8(at + 0x2000 + k * 0x200 + ATT_OF["laserSight"], rnd.random() < 0.3)
            w.write(at + 0x2000 + k * 0x200 + ATT_OF["perks"], struct.pack("<II", rnd.getrandbits(32) & rnd.getrandbits(32), rnd.getrandbits(32) & rnd.getrandbits(32)))
        for k in range(5):
            w.u32(at + 0x2800 + k * 0x100 + UNIQUE_OF["overlayReticle"], rnd.choice((1, 1, 1, 2, 3)))


WEAPON = lambda rnd: rnd.choice(W.WEAPONS + [0, W.weapon(0, 1)])
SET = lambda rnd: rnd.choice(W.WEAPONS)
WORDS = (b"tar21_mp", b"KNIFE_mp", b"a", b"", b"zz_mp")


def variants(w, rnd):
    at = OBJECTS + 0x10000
    for i, word in enumerate(WORDS):
        w.write(at + 0x100 * i, word + b"\0")
        w.u64(at + 0x1000 + 0x400 * i, at + 0x100 * i if rnd.random() < 0.8 else 0)
        w.u64(0x14265D3B0 + 8 * i, at + 0x1000 + 0x400 * i)


def table(w, rnd):
    w.write(SORTED, bytes([rnd.randrange(2)]))
    w.u32(LAST, 4)
    rows = [(hash33(word.lower()), i + 1) for i, word in enumerate(WORDS)]
    rnd.shuffle(rows)
    w.write(HASHES, b"".join(struct.pack("<Ii", *r) for r in rows))


def sort(m, mu):
    """qsort(base, count, size, compare), as the comparison (tested on its own) does it"""
    base, count, size = reg(mu, RCX), reg(mu, RDX), reg(mu, R8)
    log(struct.pack("<QQQ", base, count, size))
    rows = [bytes(mu.mem_read(base + size * i, size)) for i in range(count)]
    m.program_write(base, b"".join(sorted(rows, key=lambda r: struct.unpack("<i", r[:4])[0])))


def search(m, mu):
    """bsearch(key, base, count, size, compare)"""
    key, base, count, size = bytes(mu.mem_read(reg(mu, RCX), 4)), reg(mu, RDX), reg(mu, R8), reg(mu, R9)
    log(key + struct.pack("<QQQ", base, count, size))
    return next((base + size * i for i in range(count) if bytes(mu.mem_read(base + size * i, 4)) == key), 0)


def hashes(w, rnd):
    n = lambda s: sum(c * (119 + i) for i, c in enumerate(s))
    values = [rnd.randrange(1 << 20) for _ in range(66)]
    for s in (b"specialty_fastads", b"specialty_quieter"):
        values[rnd.randrange(66)] = n(s)
    if rnd.random() < 0.3:
        values[rnd.randrange(63)] = 0
    w.write(PERKS, struct.pack("<66i", *values))


def field(w, rnd):
    for i in range(2):
        low = rnd.choice((0.0, -1.0, 5.0))
        w.write(COMMAND + 0x100 * i, struct.pack("<IIffIIIBxxxII", rnd.choice((0, 4, 60)), 0, low, low + rnd.choice((1.0, 10.0)), rnd.choice((0xFF, 0xFF00, 0xFFFFFFFF)), 0, 0,
                                                 rnd.choice((0, 8)), rnd.choice((1, 8, 16)), 0))


def move(w, rnd):
    weapons(w, rnd)
    w.u32(SESSION, rnd.choice((0x10, 0x10, 0x10, 0)))
    w.write(PM, struct.pack("<QI", PS, 10000))
    w.u32(PS + 0xC, rnd.choice((0, 0x8000, 0x8000, 0x208000)))
    w.write(PS + 0x548, struct.pack("<II", 0, rnd.choice((0, 0, 0x20, 0xFFFFFFDF))))
    w.u32(PS + 0x204, rnd.choice((0x16, 0x16, 0x28, 0xB, 0x3C)))
    w.write(PS + 0x20C, struct.pack("<iii", rnd.choice((0, 10000, 9900, 9750, 9500, 9000, 10100)), rnd.choice((0xB, 0xB, 0x28, 0x28, 0x3C)), rnd.randrange(2)))
    w.u32(PS + 0x5B8, rnd.randrange(5))
    dvars(0x14265A860)(w, rnd)
    if rnd.random() < 0.3:
        w.write(U.DVARS + 0x100 + 0x18, struct.pack("<iiQ", 6, 0, 60))


def bgs(w, rnd):
    w.u64(TLS_BLOCK + 0x28, BGS)
    w.u64(BGS, ANIMS)
    w.u32(DEMO, rnd.choice((0, 0, 0, 0, 0, 0, 2)))
    w.u32(PS + 4, rnd.choice((0, 9, 10, 12)))
    w.u32(PS + 0x1A0, 5)
    for i in range(6):
        w.u32(ANIMS + 0x2BDC0 + 0x408 * i, rnd.choice((0, 1, 7)))
        w.write(ANIMS + 0x78 * i + 0x54, struct.pack("<iii", rnd.choice((0, 700, -1)), 0, rnd.choice((0, 0x1000, 0x1001, 0xEFFF))))
    w.write(ITEM + 0x24, struct.pack("<i", rnd.choice((0, 1, 3, 8))))
    w.u32(RAND, rnd.getrandbits(32))
    w.u64(ANIMS + 0xD1240, U.CALLBACK if hasattr(U, "CALLBACK") else 0x140636190)
    w.write(COMMAND, struct.pack("<hhhhHHIQ", rnd.choice((0, 1, 2, 3, 4)), rnd.choice((0, 1, 2, 3)), rnd.randrange(6), rnd.randrange(6), rnd.choice((0, 500, 0xFFFF)), 9, 0, rnd.choice((0, NAMES))))


def names(w, rnd):
    w.u32(0x1443C223C, rnd.choice((0, 1, 4, 5)))
    for i, word in enumerate(WORDS):
        w.write(NAMES + 0x20 * i, word + b"\0")
        w.u64(0x1443C2AC0 + 8 * i, NAMES + 0x20 * i)
    w.write(0x142657070, b"\x11" * 0x1000)


def parser(w, rnd):
    w.u32(DEMO, rnd.choice((0, 2, 2, 2)))
    w.u32(0x1425C335C, rnd.choice((8, 9, 10, 11)))
    w.write(PARSE + 0x4400, struct.pack("<i", 2))
    w.u32(PARSE + 2 * 0x440 + 0x404, rnd.randrange(300))


NOTHING = {0x140636190: lambda mu: None}
SAID = {0x140636190: "iq"}
DB = {"DB_FindXAssetHeader": some(0, NAMES)}
CASES = [
    stat("BG_IsLaserSight", **NONE, more=weapons, seeds=200, inputs=lambda rnd, a: [WEAPON(rnd)]),
    stat("BG_GetOverlayReticle", **NONE, more=weapons, seeds=200, inputs=lambda rnd, a: [SET(rnd)]),
    stat("BG_WeaponHasPerk", **NONE, more=weapons, seeds=300, inputs=lambda rnd, a: [SET(rnd), rnd.randrange(63)]),
    stat("BG_GetPerkIndexForName", **NONE, more=hashes, seeds=300, imports=U.TOLOWER,
         inputs=lambda rnd, a: [rnd.choice((b"specialty_fastads\0", b"Specialty_Quieter\0", b"\0", b"none\0", 0))]),
    stat("?Set@WeaponVariantDefHash@@QEAAXH@Z", **NONE, more=variants, seeds=60, imports=U.TOLOWER, inputs=lambda rnd, a: [("q", COMMAND), rnd.randrange(5)]),
    stat("BG_WeaponVariantNameHashCompare", **NONE, seeds=60, more=lambda w, rnd: w.write(COMMAND, struct.pack("<iiii", rnd.choice((1, 2, -5)), 0, rnd.choice((1, 2, -5)), 0)),
         inputs=lambda rnd, a: [("q", COMMAND), ("q", COMMAND + 8)]),
    stat("BG_FindWeaponForName", **NONE, more=table, seeds=100, imports={**U.TOLOWER, UTILITY + "qsort": (sort, 0), UTILITY + "bsearch": (returns(search), 0)},
         inputs=lambda rnd, a: [rnd.choice(tuple(x + b"\0" for x in WORDS) + (b"TAR21_MP\0", b"none\0", 0))]),
    stat("BG_LoadDefaultWeaponAttachment", **NONE, seeds=4, fakes=DB),
    stat("VehicleDef_Register", **NONE, seeds=4, fakes=DB, inputs=lambda rnd, a: [b"tank\0"]),
    stat("BG_GetClientFieldFloatVal", **NONE, more=field, seeds=200, fakes={"BG_GetClientField": lambda mu: COMMAND}, inputs=lambda rnd, a: [rnd.randrange(12), b"zoom\0", ("q", OBJECTS + 0x1000)]),
    stat("PM_GetMoveSpeedScale", **NONE, more=move, seeds=300, fakes={"BG_GetViewmodelWeaponIndex": lambda mu: 1, "BG_WeaponHasPerk": some(0, 1)},
         inputs=lambda rnd, a: [("q", PM), ("q", OBJECTS + 0x10000 + rnd.randrange(1, 4) * 0x4000 + 0x1000)]),
    stat("PM_GetViewHeightLerp", **NONE, more=move, seeds=900, inputs=lambda rnd, a: [("q", PM), rnd.choice((0xB, 0xB, 60, 0x28)), rnd.choice((0x28, 0x28, 0xB, 60))]),
    stat("PM_CmdScaleForStance", **NONE, more=move, seeds=500, fakes={"PM_GetViewHeightLerp": lambda mu: mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", S["rnd"].choice((0.0, 0.0, 0.25, 1.0))))[0])},
         inputs=lambda rnd, a: [("q", PM)]),
    stat("BG_InitWeaponStrings", **NONE, more=names, seeds=30, imports=U.TOLOWER),
    stat("BG_AnimScriptEventGetCommand", **NONE, more=bgs, seeds=400, fakes={"BG_FirstValidItem": some(0, ITEM, ITEM, ITEM)},
         inputs=lambda rnd, a: [("q", PS), rnd.choice((0, 1, 1, 2, 5)), ("q", RAND)]),
    stat("BG_ExecuteCommand", **NONE, more=bgs, seeds=500, fakes={"BG_PlayAnim": some(0, 5, 0xFFFFFFFF), **NOTHING}, observe=SAID,
         inputs=lambda rnd, a: [("q", PS), ("q", COMMAND), 1, 0, rnd.randrange(2)]),
    stat("BG_AnimParseError", **NONE, args="", more=parser, keep=("_local_stdio_printf_options",), seeds=60, observe={"Com_Error": "isssi"},
         fakes={"Com_GetParseThreadInfo": lambda mu: PARSE}, inputs=lambda rnd, a: [b"BG: %d of '%s'\0", rnd.randrange(-5, 5), b"a state\0"]),
]


# Where a player's classes are, and two tables' names
SETTINGS, PRESET, MODES = 0x143F011E0, 0x140A5D8EC, 0x143ED8224
CG = OBJECTS + 0x80000


def classes(w, rnd):
    w.u64(CG_ARRAY, CG)
    w.u32(CG, rnd.randrange(3))
    for i in range(3):
        w.u32(CG + 0x6B988 + 0x870 * i + 0x2C, rnd.choice((0, 1, 2, 3)))
    w.u32(PRESET, rnd.choice((10, 10, 10, 0, 1, 2)))
    w.u32(SESSION, rnd.choice((0, 0, 0, 2)))
    w.u32(MODES, rnd.choice((0, 2, 4, 0x40, 0x42)))


def surfaces(w, rnd):
    w.write(NAMES, b"0.5\0".ljust(0x20, b"\0") + b"\0")
    for i in range(31):
        w.write(NAMES + 0x100 + 0x10 * i, b"surface%d\0" % i)
        w.write(0x140A56080 + 24 * i, struct.pack("<QQQ", NAMES + 0x100 + 0x10 * i, 5, 6))


def param_name(mu):
    """Com_sprintf(name, size, "%s_%s", type, surface)"""
    surface = struct.unpack("<Q", bytes(mu.mem_read(reg(mu, X.UC_X86_REG_RSP) + 0x28, 8)))[0]
    name = U.text(mu, reg(mu, R9)) + b"_" + U.text(mu, surface)
    put(reg(mu, RCX), name + b"\0")
    return 0xFFFFFFFF if S["rnd"].random() < 0.01 else len(name)


def field_value(mu):
    """KeyValueToField(struct, field, value, ..): the field is on the caller's stack"""
    name, offset, kind = struct.unpack("<Qii", bytes(mu.mem_read(reg(mu, RDX), 16)))
    log(U.text(mu, name) + struct.pack("<ii", offset, kind))
    return S["rnd"].random() < 0.995


CASES += [
    stat("BG_UnlockablesGetLocalCACRoot", args="", more=classes, seeds=400, fakes={"Com_GametypeSettings_GetUInt": some(0, 1, 2, 2)},
         inputs=lambda rnd, a: [("q", OBJECTS + 0x600), 0, rnd.choice((0, 9, 10, 14, 15, 12, 3))]),
    stat("BG_AnimStateDef_ValidateAgainstPropertyNames", **NONE, seeds=40, keep=("I_strcmp",), calls={"BG_AnimStateDef_ParseError": "v:ssss"},
         fakes={"BG_AnimStateDef_ParseError": lambda mu: None}, inputs=lambda rnd, a: [rnd.choice((b"restart\0", b"notify\0", b"missing_legs\0", b"Restart\0", b"idle\0")), b"zombie.asd\0"]),
    stat("BG_ParsePenetrationDepthTable", **NONE, seeds=60, keep=("chkstk",), calls={"Info_ValueForKey": "s:ss", "KeyValueToField": "i:qxsiqq", "Com_sprintf": "i:xiss"},
         fakes={"Info_ValueForKey": lambda mu: NAMES + 0x20 * S["rnd"].randrange(2), "KeyValueToField": field_value, "Com_sprintf": param_name, "Com_Error": lambda mu: None},
         more=surfaces, inputs=lambda rnd, a: [b"small\0", ("q", OBJECTS + 0x1000), b"x\\1\0"]),
]
