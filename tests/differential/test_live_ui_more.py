"""live/, ui/, ddl/, bgame/ and the Lua C API (lui/hks.h), Store MP: functions other code calls most, with
test_bg_unlockables.py's and test_live_stats_store.py's parts."""
import struct

from unicorn import x86_const as X

import test_bg_unlockables as U
from harness import OBJECTS, TLS_BLOCK
from test_bg_unlockables import LUA, LUASTACK, S, command, log, put, reg, sort
from test_live_small import ACTIVE, FILES, NONE, SHARE, some, table, get_asset
from test_lui_functions import no_return
from test_live_stats_store import R8, R9, RCX, TIME, bools, stat

A, STRINGS = OBJECTS + 0x110000, OBJECTS + 0x120000
GLOBAL, CLOSURE, TEXTS = OBJECTS + 0x122000, OBJECTS + 0x123000, OBJECTS + 0x124000
CLOCK = {"winmm.dll!timeGetTime": (lambda m, mu: mu.reg_write(X.UC_X86_REG_RAX, 9003), 0)}


# ---- the Lua C API ---------------------------------------------------------------------------------------------------
def value(rnd):
    """A value of any type; a string's points to one of TEXTS"""
    kind = rnd.choice((0, 1, 1, 2, 3, 3, 4, 4, 5, 7, 9, 10))
    data = {1: rnd.randrange(3), 3: struct.unpack("<I", struct.pack("<f", rnd.choice((0.0, 1.0, -7.9, 100.5, 3e9))))[0], 4: TEXTS + 0x40 * rnd.randrange(3)}
    return struct.pack("<IIQ", kind | rnd.randrange(16) << 4, 0, data.get(kind, OBJECTS + 0x125000 + 0x20 * rnd.randrange(8)))


def lua(w, rnd):
    count = rnd.randrange(1, 6)
    w.write(LUA, bytes(0x100))
    w.u64(LUA + 0x10, GLOBAL)
    w.write(LUA + 0x48, struct.pack("<QQ", LUASTACK + 0x10 * (count + 1), LUASTACK + 0x10))
    w.write(LUASTACK, struct.pack("<QQ", 10, CLOSURE))
    for i in range(count + 2):
        w.write(LUASTACK + 0x10 * (i + 1), value(rnd))
    w.write(LUA + 0x70, value(rnd))
    w.write(GLOBAL + 0x1E0, value(rnd))
    w.u64(CLOSURE + 0x18, GLOBAL + 0x300)
    for i in range(3):
        w.write(CLOSURE + 0x30 + 0x10 * i, value(rnd))
        w.write(TEXTS + 0x40 * i, struct.pack("<QQI", 0, 3 | 1 << 63 | 1 << 62, 0) + b"12x\0")


INDEX = (1, 1, 2, 3, 5, 6, 9, 0, -1, -1, -2, -4, -6, -9, -9999, -10000, -10001, -10002, -10003, -10004, -10005)
AT = lambda rnd, a: [("q", LUA), rnd.choice(INDEX)]


def number(mu):
    """hks_str2number(text, length, number)"""
    if S["rnd"].random() < 0.3:
        return 0
    put(reg(mu, R8), struct.pack("<f", S["rnd"].choice((0.0, 12.0, -3.5, 1e10))))
    return 1


def get_table(mu):
    """hks_obj_gettable: the result goes where the hidden first argument says; the table and the key are copies"""
    log(mu.mem_read(reg(mu, R8), 16) + mu.mem_read(reg(mu, R9), 16))
    put(reg(mu, RCX), value(S["rnd"]))
    return reg(mu, RCX)


def api(name, calls=None, fakes=None, inputs=AT, **kw):
    return stat(name, **NONE, more=lua, seeds=400, inputs=inputs, calls=calls, fakes=fakes, **kw)


READS = {"calls": {"hks_str2number": "i:sqx"}, "fakes": {"hks_str2number": number}}
CASES = [
    api("lua_toboolean"),
    api("lua_isboolean"),
    api("lua_isfunction"),
    api("lua_touserdata"),
    api("lua_tonumber", **READS),
    api("lua_tointeger", **READS),
    api("lua_tostring", calls={"hks_obj_tolstring": "s:qqq"}),
    api("lua_setmetatable", calls={"hks_obj_setmetatable": "i:qqq"}),
    # the index isn't checked, so only ones that are there
    api("lua_getfield", calls={"hks_obj_gettable": "q:xqxx", "hksi_lua_pushlstring": "v:qsq"}, fakes={"hks_obj_gettable": get_table},
        inputs=lambda rnd, a: [("q", LUA), rnd.choice((1, 1, -1, 0, -10000, -10001, -10002, -10003)), rnd.choice((b"name\0", b"\0", 0))]),
]


# ---- menus -------------------------------------------------------------------------------------------------------------
DC, MENUS, ITEM_AT, TEXTDEF = A, OBJECTS + 0x126000, OBJECTS + 0x127000, OBJECTS + 0x128000


def menus(w, rnd):
    w.u32(DC, 0)
    w.u32(DC + 0x27B8, rnd.choice((0, 1, 3)))
    w.write(DC + 0x28C0, struct.pack("<iB", rnd.choice((0, 1, 3, 16)), 1))
    for i in range(16):
        w.u64(DC + 0x27C0 + 0x10 * i, MENUS + 0x200 * (i % 4))
        w.write(DC + 0x238 + 0x10 * i, struct.pack("<QQ", 0, MENUS + 0x200 * (i % 4)))
    for i in range(4):
        w.u32(MENUS + 0x200 * i + 0x5C, rnd.choice((0, 0, 4, 6, 2)))
        w.u32(MENUS + 0x200 * i + 0xB8, rnd.choice((0, 1)))


def menu_item(w, rnd):
    w.write(ITEM_AT, bytes(rnd.randrange(256) for _ in range(0x158)))
    w.u32(ITEM_AT + 0xB4, rnd.randrange(24))
    w.u64(ITEM_AT + 0xE8, TEXTDEF)
    w.write(TEXTDEF, bytes(rnd.randrange(256) for _ in range(0x98)))


def maps(w, rnd):
    w.u32(0x142132800, rnd.choice((0, 1, 3)))
    for i in range(3):
        w.write(0x142126570 - 0x10 + 0xC2A8 + 0x140 * i, (b"MPUI_%d" % i).ljust(32, b"\0") + (b"mp_%d" % i).ljust(24, b"\0"))


def playlists(w, rnd):
    w.write(0x144295D88, bytes([rnd.random() < 0.8]))
    w.u32(0x144115060, rnd.choice((0, 1, 5, 199, 200, 0xFFFFFFFF)))
    for i in range(200):
        few = rnd.random() < 0.03
        w.write(0x1440ACE10 + 0x78 * i + 0x28, struct.pack("<iii", rnd.choice((-1, 0, 3)) if few else -1, 0, rnd.choice((0, 1, 4)) if few or i < 6 else 0))


TAGS = tuple(a + b + c for a in (b"C", b"c", b"\xE7", b"{", b"x") for b in (b"O", b"0", b"\xF3", b"\xD8", b"x") for c in (b"D", b"d", b"D7", b"x")) + \
    (b"3arc", b"3ARC", b"3arx", b"", b"CO", b"C", b"4arc", b"3ar")
EMAILS = (b"a@b.c", b"a.b@c.d.e", b"a@b", b"@b.c", b"a.@b.c", b"a@.b", b"a@b..c", b"a@b.", b"", b"a b@c.d", b"a(b@c.d", b"a@b,c.d", b"\"a b\"@c.d", b"\"a\\\"b\"@c.d",
          b"\"a\\ b\"@c.d", b"\"ab@c.d", b"\"ab\"x@c.d", b"\"ab\".c@d.e", b"a\"b@c.d", b"a.\"b\"@c.d", b"\"a\"\"b\"@c.d", b"a@", b"a", b"\"a\x01b\"@c.d", b"a@b\xE9.c",
          b"a\x7F@b.c", b"\"\\\x01\"@c.d", b"\"\\", b"\"\"@c.d", b"\"a\".@b.c", b"\"a\"")
one = lambda words: lambda rnd, a: [rnd.choice(words) + b"\0"]
CASES += [
    stat("Menus_AnyFullScreenVisible", **NONE, more=menus, seeds=100, inputs=lambda rnd, a: [("q", DC)]),
    stat("Menus_CloseAll", **NONE, more=menus, seeds=60, inputs=lambda rnd, a: [0, ("q", DC)]),
    stat("Item_PropertiesToAnimState", **NONE, more=menu_item, seeds=100, inputs=lambda rnd, a: [("q", ITEM_AT), ("q", A)]),
    stat("UI_GetMapDisplayName", **NONE, more=maps, seeds=100, keep=("I_stricmp",), inputs=one((b"mp_0", b"MP_1", b"mp_2", b"mp_7", b""))),
    stat("Playlist_GetCurrentId", **NONE, more=playlists, seeds=200),
    stat("UI_CheckCODClanTag", **NONE, ret="bool", seeds=300, inputs=one(TAGS)),
    stat("UI_Keyboard_ParseEmail", **NONE, seeds=300, inputs=one(EMAILS)),
    stat("PC_SourceError", "isi", **NONE, seeds=20, inputs=lambda rnd, a: [3, rnd.choice((b"expected %d\n\0", b"no numbers\0")), rnd.randrange(99)],
         keep=("_local_stdio_printf_options",)),
]


# ---- live --------------------------------------------------------------------------------------------------------------
QUEUE, UNIFIED, XFRIENDS, SETS = 0x14430A7F0, 0x144270A50, 0x143033640, 0x143039A20

CELLS = OBJECTS + 0x5900  # the texts of test_live_small.py's table


def tracker(w, rnd):
    table(w, rnd)
    for i in range(9):
        w.write(CELLS + 8 * i, rnd.choice((b"0", b"1", b"3", b"4", b"-1", b"199", b"200", b"x", b"")) + b"\0")
    w.u64(0x1421615E8, rnd.choice((0, OBJECTS + 0x5000, OBJECTS + 0x5000)))


def queue(w, rnd):
    tracker(w, rnd)
    full = rnd.random() < 0.3
    for i in range(96):
        ent = rnd.choice((7, 8, 1 << 33)) if full or rnd.random() < 0.1 else 0
        w.write(QUEUE + 0x18 * i, struct.pack("<h6xQii", rnd.choice((3, 4, 198, 199)), ent, rnd.randrange(20), rnd.randrange(4)))
    if full and rnd.random() < 0.5:
        w.write(QUEUE + 0x18 * 95, struct.pack("<h6xQii", 3, 0, 0, 1))
    w.write(QUEUE + 0x900, struct.pack("<BxxxI", rnd.randrange(2), 77))


def friends(w, rnd):
    for c in range(2):
        count = rnd.choice((0, 1, 5, 100))
        w.u32(XFRIENDS + 0x5AA8 * c + 0x5AA0, count)
        for i in range(6):
            w.u32(XFRIENDS + 0x5AA8 * c + 0xE8 * i, rnd.randrange(4))
        w.write(UNIFIED + 0x328 * c, b"".join(struct.pack("<Q", 0 if rnd.random() < 0.15 else XFRIENDS + 0x5AA8 * c + 0xE8 * rnd.randrange(6)) for _ in range(100)))
        w.write(UNIFIED + 0x328 * c + 0x320, struct.pack("<ii", rnd.choice((0, 1, 2, 6, 100)), rnd.randrange(4)))


def group_sets(w, rnd):
    w.u32(0x144270D84, rnd.choice((0, 2, 2, 2)))
    for i, (name, count, named) in enumerate(((b"online", 3, True), (b"map", 5, False))):
        w.write(STRINGS + 0x40 * i, name + b"\0")
        w.write(SETS + 0x20 * i, struct.pack("<QQQii", STRINGS + 0x40 * i, 0, STRINGS + 0x200 if named else 0, rnd.choice((count, count, 0)), 10 * i))
    for i in range(3):
        w.u64(STRINGS + 0x200 + 8 * i, STRINGS + 0x300 + 0x20 * i)
        w.write(STRINGS + 0x300 + 0x20 * i, b"group%d\0" % i)


PATHS = (b"online", b"ONLINE/group1", b"online/Group2", b"online/none", b"online/", b"map", b"map/0", b"map/4", b"map/5", b"map/6", b"map/-1", b"ma", b"maps/1", b"")


def presence(w, rnd):
    bools(0x1425A3078)(w, rnd)
    w.write(0x144272F28, bytes(rnd.choice((3, 7, 0)) for _ in range(0x40)))
    w.write(0x144270D82, b"\0")


def bans(w, rnd):
    for i in range(14):
        w.write(0x14301F3D8 + 0x18 * i, struct.pack("<qI", rnd.choice((0, 1, 2, 3, 1 << 32 | 1)), rnd.choice((0, 0x64FFFFFF, 0x65000200, 0x66000000))))


def hosting(w, rnd):
    bools(0x142580C30)(w, rnd)
    w.u32(0x140A56AF4, rnd.choice((1, 2, 3, 3)))
    w.write(0x140A4FCFD, bytes([rnd.random() < 0.8]))
    w.u32(0x14430B458, rnd.choice((0xFFFFFFFF, 0, 100, 5000)))


def file_share(w, rnd):
    w.u64(FILES, SHARE)
    w.u32(SHARE + 0x14, 9)
    w.u32(SHARE + 0x7EF74, rnd.choice((0, 1, 99, 100, 101, 200, 205)))
    w.write(SHARE + 0x7EF78 + 0x32000, struct.pack("<i", 5))
    w.write(SHARE + 0x7EF78 + 0x32008 + 0x32000, struct.pack("<i", 6))
    for i in range(210):
        w.u64(SHARE + 0xE35D0 + 8 * i, A + 0x10 * (i % 32))
    for i in range(32):
        w.u64(A + 0x10 * i + 8, rnd.getrandbits(64))
    w.u64(ACTIVE, 0x1234)


def stats_wanted(mu):
    """dwReadStatsForUsersFromLbs(controller, boards, how many, files, how many, results): the files are the caller's"""
    count = struct.unpack("<I", bytes(mu.mem_read(reg(mu, X.UC_X86_REG_RSP) + 0x28, 4)))[0]
    log(mu.mem_read(reg(mu, R9), 8 * min(count, 200)))
    return S["rnd"].choice((0, OBJECTS + 0x800, OBJECTS + 0x800))


def copied(w, rnd):
    w.write(0x14302AB40 + 0xA28, struct.pack("<ii", rnd.choice((0, 1, 1, -1)), rnd.choice((2, 3))))
    w.u64(0x14302AB48, rnd.choice((0, 77, 1 << 40)))


def boards(mu):
    log(mu.mem_read(reg(mu, R9), 16))


def file_ops(w, rnd):
    command(((b"0", b"1", b"2", None),))(w, rnd)
    w.write(0x14304DF10, bytes(rnd.randrange(256) for _ in range(0x150)) * 3)


ENT = lambda rnd: ("q", rnd.choice((0, 7, 7, 8, 1 << 33)))
ROWS = {"StringTable_GetAsset": get_asset, "?StringTable_LookupRowNumForValue@@YAHPEBUStringTable@@HPEBD@Z": some(0, 1, 2, 3, 0xFFFFFFFF)}
ASSET = {"StringTable_GetAsset": "v:sx"}
CASES += [
    stat("LiveTracker_GetColType", **NONE, more=tracker, seeds=300, fakes=ROWS, inputs=lambda rnd, a: [rnd.randrange(200)]),
    stat("LiveTracker_GetColumnByName", **NONE, more=tracker, seeds=300, fakes=ROWS, inputs=lambda rnd, a: [b"kills\0"]),
    stat("LiveTracker_SetItem", **NONE, more=queue, seeds=300, imports=CLOCK, fakes={"LiveTracker_GetColType": some(0xFFFFFFFF, 0, 1, 2, 3)},
         inputs=lambda rnd, a: [rnd.choice((-1, 0, 5, 95, 96)), rnd.choice((-1, 0, 5, 199, 200)), ("q", 77), rnd.randrange(20)]),
    stat("LiveTracker_WriteByID", **NONE, more=queue, seeds=300, fakes={"LiveTracker_SetItem": some(0, 1, 1)},
         inputs=lambda rnd, a: [rnd.choice((3, 4, 198, 199)), rnd.choice((ENT(rnd), ("q", 9))), 5]),
    stat("FriendsUnified_UpdateList", **NONE, more=friends, seeds=60, inputs=lambda rnd, a: [rnd.randrange(2)]),
    stat("FriendsUnified_SortList", **NONE, more=friends, seeds=100, imports={"api-ms-win-crt-utility-l1-1-0.dll!qsort": (sort, 0)}, inputs=lambda rnd, a: [rnd.randrange(2)]),
    stat("LiveGroups_GetGroupID", **NONE, ret="bool", more=group_sets, seeds=300, keep=("I_strnicmp", "I_stricmp"),
         inputs=lambda rnd, a: [rnd.choice(PATHS) + b"\0", ("q", A), ("q", A + 8)]),
    stat("Live_SetLobbyPresence", **NONE, more=presence, seeds=200, inputs=lambda rnd, a: [rnd.randrange(3)]),
    stat("Live_GetMapIndex", **NONE, seeds=100, inputs=one((b"unknown_mp", b"mp_la", b"mp_dockside", b"mp_nuketown_2020", b"none", b"", b"mp_l"))),
    stat("Store_IsUserPenalized", **NONE, ret="bool", more=bans, seeds=200, imports=TIME, inputs=lambda rnd, a: [rnd.choice((0, 1, 2, 3, 12, -1))]),
    stat("Store_SetLanChallengeResponse", **NONE, more=bools(0x142581728), seeds=200, imports=CLOCK, inputs=lambda rnd, a: [rnd.randrange(18), ("q", rnd.getrandbits(64))]),
    stat("?Live_CanHostServer@@YA_NW4ControllerIndex_t@@HPEAH@Z", "iip", **NONE, ret="bool", more=hosting, seeds=300,
         fakes={"Live_GetNecessaryBandwidth": some(0, 100, 101, 9000)}, inputs=lambda rnd, a: [0, 8, ("q", A)]),
    stat("LiveFileshare_GetVoteStats", **NONE, more=file_share, seeds=20, calls={"LiveFileshare_GetStats": "v:iiixxqi"}, fakes={"LiveFileshare_GetStats": boards},
         inputs=lambda rnd, a: [0, rnd.choice((0, 100))]),
    stat("LiveFileshare_GetStats", **NONE, more=file_share, seeds=300, calls={"dwReadStatsForUsersFromLbs": "q:iqixiq", "TaskManager2_CreateTask": "q:qiqi"},
         fakes={"dwReadStatsForUsersFromLbs": stats_wanted, "TaskManager2_CreateTask": lambda mu: S["rnd"].choice((0, A + 0x800))},
         inputs=lambda rnd, a: [0, rnd.randrange(2), rnd.choice((0, 0, 100, 150, 200)), ("q", A + 0x400), 4, ("q", 0x140912DF0), rnd.choice((3, 4))]),
    stat("LiveFileshare_Copy_DownloadDescriptorSuccess", **NONE, more=copied, seeds=60),
    stat("LiveStorage_PublisherStorageFetchFFOTDNotFound", **NONE, seeds=10, more=lambda w, rnd: w.write(0x1442DA690, b"\xAA" * 0x60)),
    stat("SV_FreeFileOp", **NONE, more=file_ops, seeds=60),
]

# ---- ddl, bgame --------------------------------------------------------------------------------------------------------
BUFFER, DEF, BGS, SCRIPT = OBJECTS + 0x130000, OBJECTS + 0x129000, OBJECTS + 0x12A000, OBJECTS + 0x129100


def definition(w, rnd):
    bools(0x1425A1EC0)(w, rnd)
    w.write(DEF, struct.pack("<ii", rnd.choice((1, 0x12345678)), rnd.choice((0, 8, 9, 400, -384))))
    w.write(BUFFER, bytes(range(256)))


def script(w, rnd):
    w.u64(TLS_BLOCK + 0x28, BGS)
    for c in range(2):
        w.write(BGS + 0x870 * c + 0x64C, struct.pack("<25I", *(rnd.choice((0, 1, 2, 3)) for _ in range(25))))
    items = rnd.choice((0, 1, 3, 5))
    w.u32(SCRIPT, items)
    for i in range(5):
        at = SCRIPT + 0x100 + 0x128 * i
        w.u64(SCRIPT + 8 + 8 * i, at)
        w.write(at, struct.pack("<i", rnd.choice((0, 1, 2, 4))) + b"".join(struct.pack("<ii", rnd.randrange(25), rnd.randrange(4)) for _ in range(4)))


def held(w, rnd):
    w.write(A, bytes(0x500))
    for i in range(15):
        w.u32(A + 0x248 + 0x1C * i, rnd.randrange(8))
        w.u32(A + 0x3EC + 4 * i, rnd.randrange(300))
        w.u32(A + 0x428 + 4 * i, rnd.randrange(40))


SIZES = lambda rnd: rnd.choice((0, 47, 48, 49, 50, 97, 98, 200))
CASES += [
    stat("DDL_ResetAndAssociateBuffer", **NONE, more=definition, seeds=200, 
         inputs=lambda rnd, a: [("q", BUFFER), SIZES(rnd), ("q", rnd.choice((DEF, DEF, DEF, 0)))]),
    stat("DDL_AssociateBufferNonDestructive", **NONE, more=definition, seeds=300, calls={"DDL_ValidateHeader": "i:qiqss"},
         fakes={"DDL_ValidateHeader": some(0, 0, 1), "Com_Error": no_return},
         inputs=lambda rnd, a: [("q", rnd.choice((BUFFER,) * 5 + (0,))), SIZES(rnd), ("q", rnd.choice((DEF, DEF, DEF, 0))), b"ddl_mp\0", b"x\0"]),
    stat("BG_FirstValidItem", **NONE, more=script, seeds=300, inputs=lambda rnd, a: [rnd.randrange(2), ("q", SCRIPT)]),
    stat("BG_WeaponAmmo", **NONE, more=held, seeds=100, inputs=lambda rnd, a: [("q", A), rnd.randrange(8)],
         calls={"BG_GetWeaponForAmmoPool": "i:i", "BG_GetWeaponForAmmoClip": "i:i"},
         fakes={"BG_GetWeaponForAmmoPool": some(0, 1, 2, 9), "BG_GetWeaponForAmmoClip": some(0, 1, 2, 9)}),
]
