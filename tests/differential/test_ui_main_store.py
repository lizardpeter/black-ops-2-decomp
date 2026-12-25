"""ui/, Store MP: the menus' small functions of ui_main.cpp and the files around it."""
import struct

from unicorn import x86_const as X

import test_bg_unlockables as U
from harness import OBJECTS
from test_bg_unlockables import S, command, log, put, reg
from test_live_stats_store import R8, R9, RCX, RDX, also, returns, stat
from test_live_storage_store import CLOCK

UI, CLIENTS, SHARED, USERS, MAPNAME = 0x1421214C0, 0x140E61790, 0x142126570, 0x143051578, 0x1421213C0
MENUS, ITEM, TEXT = OBJECTS + 0x1000, OBJECTS + 0x3000, OBJECTS + 0x800
NONE = {"stats": False}
some = lambda *values: lambda mu: S["rnd"].choice(values)
STACK = lambda mu, i: struct.unpack("<Q", bytes(mu.mem_read(reg(mu, X.UC_X86_REG_RSP) + 8 + 8 * i, 8)))[0]


def users(w, rnd):
    for i in range(2):
        w.u64(USERS + 0x1170 * i + 0x1140, 0x900000000 + i)
        w.u32(USERS + 0x1170 * i + 0x1160, rnd.choice((0, 1, 2, 3, -1 & 0xFFFFFFFF)))


def menus(w, rnd):
    w.write(UI, bytes(0x30))
    w.u32(UI + 0x27B8, rnd.choice((0, 3, 3, 3)))
    count = rnd.randrange(5)
    w.u32(UI + 0x28C0, count)
    for i in range(4):
        w.write(MENUS + 0x200 * i, bytes(0x200))
        w.u32(MENUS + 0x200 * i + 0x5C, rnd.choice((6, 4, 2, 0, 0xFF)))
        w.u64(UI + 0x27C0 + 0x10 * i, MENUS + 0x200 * rnd.randrange(4))
    w.write(CLIENTS, struct.pack("<II", 0xFFFFFFFF, rnd.choice((8, 0xFF, 0xF7, 0))))


def item(w, rnd):
    w.write(ITEM, bytes(0x158))
    w.u32(ITEM + 0x5C, rnd.choice((4, 4, 4, 6, 2)))
    w.u32(ITEM + 0xE0, rnd.choice((0, 4, 8, 12, 3)))
    w.u32(ITEM + 0x100, rnd.choice((0, 1, 1)))
    w.u64(ITEM + 0xF0, MENUS)
    bits = rnd.getrandbits(64)
    w.write(SHARED + 0x2F730, struct.pack("<QQ", bits, rnd.getrandbits(64)))
    w.write(ITEM + 0x118, struct.pack("<QQ", bits & rnd.getrandbits(64) if rnd.random() < 0.9 else rnd.getrandbits(64),
                                      bits | rnd.getrandbits(64) if rnd.random() < 0.9 else rnd.getrandbits(64)))


def maps(w, rnd):
    names = (b"mp_dockside", b"mp_raid", b"MP_Nuketown", b"")
    w.u32(SHARED + 0xC290, rnd.choice((0, 1, 3, 5)))
    for i in range(6):
        at = SHARED + 0xC298 + 0x140 * i
        w.write(at, b"MPUI_%d\0" % i)
        w.write(at + 0x20, rnd.choice(names) + b"\0")
    w.write(MAPNAME, rnd.choice(names[:3]).lower() + b"\0")


def evaluate(mu):
    """EvaluateExpression(client, item, statement, result)"""
    rnd = S["rnd"]
    kind = rnd.choice((0, 0, 1, 1, 2))
    value = struct.pack("<iI", rnd.choice((0, 1, -1)), 0) if kind == 0 else struct.pack("<fI", rnd.choice((0.0, 0.5, 1.0, -2.0)), 0) if kind == 1 \
        else struct.pack("<Q", TEXT + 8 * rnd.randrange(3))
    put(TEXT, b"0\0" + bytes(6) + b"12\0" + bytes(5) + b"x\0")
    put(reg(mu, R9), struct.pack("<iI", kind, 0) + value)
    return rnd.random() < 0.85


def feeder_data(mu):
    """UI_FeederData(client, item, key, string, number)"""
    put(TEXT, b"action 1\0")
    put(reg(mu, R9), struct.pack("<Q", TEXT))


def game_types(mu):
    put(SHARED + 0x57C, struct.pack("<i", S["rnd"].choice((0, 1, 9))))


def decode(mu):
    """utf8_to_utf32(text, length, out)"""
    rnd = S["rnd"]
    put(reg(mu, R8), struct.pack("<i", rnd.choice((0x41, 0x7F, 0x80, 0xE9, 0x7FF, 0x800, 0x4E00, 0xFFFF, 0x1F600, 0x10FFFF, 0x41, 0x61, 0))
                                 if rnd.random() < 0.6 else 0x61))
    return reg(mu, RCX) + 1


CASES = [
    stat("UI_SetClanName", **NONE, more=users, seeds=200, fakes={"UI_CheckCODClanTag": some(0, 1, 1), "Clan_GetName": lambda mu: TEXT},
         inputs=lambda rnd, a: [rnd.randrange(2), rnd.choice((b"3arc\0", b"\0", 0))]),
    stat("UI_CheckClanNameCmd", **NONE, seeds=5, fakes={"Clan_GetName": lambda mu: TEXT}),
    stat("Menu_IsMenuOpenAndVisible", **NONE, more=menus, seeds=200, fakes={"Menus_FindByName": lambda mu: S["rnd"].choice((0, MENUS, MENUS + 0x200, MENUS + 0x400))},
         inputs=lambda rnd, a: [rnd.choice((0, 0, 0, -1)), b"menu\0"]),
    stat("UI_CloseFocusedMenu", **NONE, more=menus, seeds=300, inputs=lambda rnd, a: [rnd.choice((0, 0, 0, -1))]),
    stat("UI_RaiseFeederEvent", **NONE, more=item, seeds=60, calls={"UI_FeederData": "b:iqsxx"},
         fakes={"Menu_GetMatchingItemByNumber": lambda mu: ITEM, "UI_FeederData": feeder_data}, inputs=lambda rnd, a: [0, ("q", ITEM), rnd.choice((b"onSelect\0", b"\0"))]),
    stat("UI_GetMapLocationName", **NONE, ret="cstr", more=maps, seeds=200, keep=("I_stricmp",)),
    stat("UI_GetGameTypesList", **NONE, more=lambda w, rnd: w.write(SHARED + 0xB48C, b"\x55" * 0x100), seeds=30,
         fakes={"UI_GetGameTypesList_FastFile": game_types, "Com_Error": lambda mu: None}),
    stat("Item_IsVisible", **NONE, more=item, seeds=500, calls={"EvaluateExpression": "b:iqqx"},
         fakes={"EvaluateExpression": evaluate, "Item_EnableShowViaDvar": some(0, 1, 1)}, inputs=lambda rnd, a: [0, 0, ("q", ITEM)]),
    stat("UI_Keyboard_EmailEntry_f", **NONE, seeds=3),
    stat("SE_GetString_FastFile", **NONE, seeds=30, more=lambda w, rnd: w.u64(ITEM, TEXT), fakes={"DB_FindXAssetHeader": some(0, ITEM, ITEM)},
         inputs=lambda rnd, a: [b"MENU_OK\0"]),
    stat("UI_ToUpper", **NONE, seeds=300, fakes={"utf8_to_utf32": decode, "utf32_toupper": lambda mu: reg(mu, RCX) & 0xFFFFFFFF},
         calls={"utf8_to_utf32": "q:six"}, inputs=lambda rnd, a: [b"a" * rnd.choice((0, 1, 5, 30, 400, 600)) + b"\0"]),
]


# The pictures of files, an email address, and a word of a string table
KEYS, PICTURES, MINE = 0x144115570, 0x144115070, 0x144115760
TABLE, CELLS, ADDRESS, SENT = OBJECTS + 0x5000, OBJECTS + 0x5100, 0x140E4BA88, 0x1440A3CE0
UTILITY = "api-ms-win-crt-utility-l1-1-0.dll!"


def pictures(w, rnd):
    for i in range(20):
        w.write(KEYS + 0x18 * i, struct.pack("<QQii", rnd.choice((TEXT, TEXT + 8, 0)), 0, rnd.randrange(1, 4), 0))
        w.u32(PICTURES + 0x40 * i + 4, rnd.choice((4, 4, 3, 0)))
    if rnd.random() < 0.4:
        w.write(KEYS, bytes(0x18 * 20))
    w.u32(MINE + 4, rnd.choice((4, 3)))


def address(w, rnd):
    texts = (b"a@b.com", b"A@b.com", b"c" * 70, b"c" * 64, b"")
    for i, t in enumerate(texts):
        w.write(TEXT + 0x80 * i, t + b"\0")
    kind, at = rnd.choice((8, 8, 7)), U.DVARS + 0x100
    w.write(at + 0x18, struct.pack("<iiQ", kind, 0, TEXT + 0x80 * rnd.randrange(5) if kind == 8 else rnd.randrange(3)))
    w.write(at + 0x50, struct.pack("<iiQ", rnd.choice((0, 3, 3)), 0, at + 0x80))
    w.write(at + 0x80, struct.pack("<3Q", *(TEXT + 0x80 * k for k in (0, 2, 4))))
    w.u64(ADDRESS, at if rnd.random() < 0.95 else 0)
    w.write(SENT, rnd.choice(texts).ljust(64, b"\0")[:63] + b"\0")


def words(w, rnd):
    command((U.NUMBERS, (b"0", b"1", b"2", b"9", b"-1", b""), (b"ui_word", b"", b"other")))(w, rnd)
    columns, rows = rnd.choice((1, 2, 3)), rnd.choice((0, 1, 4))
    w.write(TABLE, struct.pack("<QiiQQ", 0, columns, rows, CELLS, 0))
    for i in range(columns * max(rows, 1)):
        w.write(CELLS + 0x10 * i, struct.pack("<Qi4x", 0 if rnd.random() < 0.15 else CELLS + 0x800 + 8 * (i % 9), 0))
    for i in range(9):
        w.write(CELLS + 0x800 + 8 * i, b"word%d\0" % i)


CASES += [
    stat("UI_Screenshot_IsReady", **NONE, more=pictures, seeds=200, inputs=lambda rnd, a: [rnd.choice((0, 1, 2, 3, 4, -1)), ("q", rnd.choice((TEXT, TEXT + 8)))]),
    stat("UI_Keyboard_CheckValidEmail", **NONE, more=address, seeds=300, keep=("I_strncmp", "I_strncpyz"), calls={"dwRecordEventFormat": "v:iiss"},
         fakes={"UI_Keyboard_ParseEmail": some(0, 1, 1, 1)}),
    stat("CL_SelectStringTableEntryInDvar_f", **NONE, more=words, seeds=400, observe={"_Dvar_RegisterString": "ssi"}, calls={"StringTable_GetAsset": "v:sx"},
         fakes={"StringTable_GetAsset": lambda mu: put(reg(mu, RDX), struct.pack("<Q", TABLE)), "Dvar_FindMalleableVar": some(0, ITEM), "_Dvar_RegisterString": lambda mu: 0, "G_ExitAfterConnectPaths": some(0, 0, 0, 1)},
         imports={**CLOCK, UTILITY + "srand": (lambda m, mu: log(struct.pack("<I", reg(mu, RCX) & 0xFFFFFFFF)), 0),
                  UTILITY + "rand": (returns(lambda m, mu: S["rnd"].choice((0, 0x7FFF, 0x4000, S["rnd"].randrange(0x8000)))), 0)}),
]
