"""lui/lui_cod_functions.cpp, Store MP: the rest of the Engine functions, with test_lui_functions.py's parts: playlists,
the emblem editor, the scoreboard, and those that always answer the same."""
import struct

import test_bg_unlockables as U
from test_bg_unlockables import LUA, LUASTACK, S, case, put, reg
from test_live_stats_store import R8, RDX, TIME, also, dvars
from test_lui_functions import (A, CG0, IS_NUMBER, L, XUID, cgame, clients, filled, modes, names, parties, some, stack,
                                state)
from test_lui_functions_more import players

PLAYLISTS, CATEGORIES, HAVE_PLAYLISTS = 0x1440ACE10, 0x1440B2BD0, 0x144295D88
OPTIONS, EMBLEM, WEAPONS = 0x1443C00C0, 0x1440A2730, 0x14265D3B0
DOWNLOAD_PHASE, DOWNLOAD_WRITER, DOWNLOAD_SIZE = 0x142656970, 0x1426568E4, 0x142656928


def playlists(w, rnd):
    """Six playlists and four categories, some of them empty"""
    modes(w, rnd)
    clients(w, rnd)
    w.write(HAVE_PLAYLISTS, bytes([rnd.choice((0, 1, 1))]))
    for i in range(8):
        w.write(U.STRINGS + 0x20 * i, (b"name %d" % i if i else b"") + b"\0")
    for i in range(6):
        w.u64(PLAYLISTS + 0x78 * i + 0x18, rnd.choice((0, U.STRINGS, U.STRINGS + 0x20, U.STRINGS + 0x40)))
        w.write(PLAYLISTS + 0x78 * i + 0x28, struct.pack("<iii", rnd.choice((-1, 0, 1, 2, 3)), 0, rnd.choice((0, 1, 5, 5))))
    for i in range(4):
        w.write(CATEGORIES + 0x70 * i, struct.pack("<QQ", U.STRINGS + 0x60, rnd.choice((0, U.STRINGS, U.STRINGS + 0x80))))
        w.u32(CATEGORIES + 0x70 * i + 0x4C, rnd.choice((0, 1, 1)))
        w.u32(CATEGORIES + 0x70 * i + 0x60, rnd.choice((-1, 0, 1, 3)) & 0xFFFFFFFF)


def three_to_six(w, rnd):
    """The state with that many arguments"""
    state(w, rnd)
    w.write(LUA + 0x48, struct.pack("<QQ", LUASTACK + 0x10 * rnd.randrange(3, 7), LUASTACK))


def options(w, rnd):
    for i in range(6):
        w.u32(U.OPTION_COUNTS + 4 * i, rnd.randrange(4))
    for i in range(20):
        w.write(OPTIONS + 0x40 * i, bytes(rnd.randrange(256) for _ in range(0x38)) + bytes([rnd.choice((0, 1, 1))]) + bytes(7))


def layers(w, rnd):
    """The emblem being edited: often without any layer"""
    empty = rnd.random() < 0.4
    for i in range(33):
        w.write(EMBLEM + 0x2C * i, bytes(rnd.randrange(256) for _ in range(0x2C)))
        if empty or rnd.random() < 0.6:
            w.write(EMBLEM + 0x2C * i, b"\xff\xff")
    if empty and rnd.random() < 0.5:
        w.write(EMBLEM + 0x2C * rnd.choice((0, 31)), b"\0\0")
    w.u32(0x144093E4C, rnd.randrange(3))
    w.u32(0x1440A25A4, rnd.choice((-1, 0, 7)) & 0xFFFFFFFF)


def weapons(w, rnd):
    names(0x140A57C80, 9)(w, rnd)
    for i in range(256):
        w.u64(WEAPONS + 8 * i, A + 0x20 * (i % 4))
    for i in range(4):
        w.u64(A + 0x20 * i + 0x10, A + 0x1000 * (i + 1))
        w.u32(A + 0x1000 * (i + 1) + 0x34, rnd.randrange(9))


def client_name(mu):
    """CL_GetClientName(client, index, name, size, ..)"""
    put(reg(mu, R8), b"a name\0")
    return 1


def download(w, rnd):
    w.u32(DOWNLOAD_PHASE, rnd.choice((0, 1, 2, 4, 5, 6, 7)))
    w.u32(DOWNLOAD_WRITER, rnd.choice((0, 0x10000, 0x23456, 0x80000000)))
    w.u32(DOWNLOAD_SIZE, rnd.choice((0, 0x10001, 0x30000, 0x90000000)))


def scoreboard(w, rnd):
    cgame()(w, rnd)
    w.u32(0x14212560C, rnd.choice((7, 8, 8, 9, 10, 10, 11)))
    w.u32(0x140E61794, rnd.choice((8, 8, 8, 0xFFFFFFFF, 0xFFFFFFF7)))


def locked(w, rnd):
    clients(w, rnd)
    filled(0x1443C54F8 - 0x24, 0x24 * 5)(w, rnd)
    for i in range(-1, 4):
        w.write(0x1443C54F8 + 0x24 * i, bytes([rnd.choice((0, 0, 1))]))
    w.u32(0x140E61794, rnd.choice((0, 0xFFFFFFEF, 0x10, 0xFFFFFFFF)))


TABLE = {"more": U.table, "calls": U.FACTION_CALLS, "fakes": U.FACTION_FAKES, "seeds": 150}

CASES = [
    # playlists, the party
    L("GetPlaylistIconName", more=playlists, ints=range(6), seeds=120),
    L("GetPlaylistCategoryFilter", more=playlists, ints=range(6), seeds=120),
    L("GetPlaylistSuperCategoryID", more=playlists, ints=range(6), seeds=120),
    L("FetchLeagueLbData", base=three_to_six, seeds=100, calls={"League_FetchLbDataByRank": "b:iqqii"}, **XUID),
    L("PartyHostSetUIEvent", more=parties, seeds=200, calls={"PartyHost_GamestateChanged": "v:qx"}, imports=TIME),
    L("DoesPartyHaveDLCForMap", more=also(parties, modes), seeds=200, fakes={"Live_GetMapIndex": some(-1, 0, 5, 20, 39), "Live_CurrentFullPartyMapPackFlags": some(0, 2, 6, 0x1F6)}),

    # classes, items, game type settings
    L("EquipBonusCard"),
    L("UnequipBonusCard"),
    case("BonusCardAction@LUI", more=state, seeds=40, inputs=lambda rnd, a: [("q", LUA), ("q", rnd.randrange(2))], strings=("", "bonuscard_primary")),
    L("AreAllItemsFree", more=modes, seeds=300),
    L("HasDLCForItem", more=clients, **IS_NUMBER),
    L("GetIsEliteLockedForItemOption", more=options, ints=range(-1, 19), seeds=200),
    L("GetGametypeSetting", base=stack, seeds=200, fakes={"Com_GametypeSettings_GetDDLMemberTypeForSetting": some(0xFFFFFFFF, 0, 2, 3, 4, 5, 6, 7, 8)}),

    # the emblem editor
    *(L(n, more=layers, **IS_NUMBER) for n in ("GetEmblemScaleMode", "GetTotalUsedSlots", "IsEmblemEmpty", "GetUsedLayerCount")),

    # the match, the menus, tables
    L("GetRankName", **TABLE, keep=("Com_sprintf",), ints=(0, 1, 12, 55, 12345, -7)),
    L("TableGetColumnValueForRow", **{**TABLE, "calls": {"StringTable_GetAsset": "v:sx"}, "fakes": {"StringTable_GetAsset": U.FACTION_FAKES["StringTable_GetAsset"]}}, ints=range(-1, 7)),
    L("IsWeaponType", more=weapons, ints=(0, 1, 2, 3, 255, 256, 0x1203), strings=(None, "", "name 1", "name 2", "name", "name 11"), seeds=300),
    L("GetSizeString", ints=(0, 1, 1023, 1024, 1048575, 1048576, 5000000, -1, 0x7FFFFFFF), calls={"va": "s:sqs"}),
    L("ServerListUpdateFilter", more=also(clients, dvars(0x142155CF8)), ints=(0, 1, 2), calls={"UI_FeederSelection": "v:ixfi"}, seeds=100),
    L("GetPlayerNameForClientNum", more=clients, ints=(0, 1, 2), calls={"CL_GetClientName": "i:iixib"}, fakes={"CL_GetClientName": client_name}),
    L("IsInputLocked", more=locked, ints=(0, 1, 2), seeds=200),
    L("SetObjectiveIcon", more=also(CG0, filled(0x1428382C8, 8)), ints=(0, 1), seeds=100, strings=("", "waypoint")),
    L("ShowGamerCard", more=also(clients, players), ints=(0, 1, 2, 17), seeds=100),
    L("CloseScoreboard", more=scoreboard, ints=(0, 0, 1), seeds=400),
    L("GetDemoStreamedDownloadProgress", more=download, seeds=200),
    L("PurchaseMTX", base=stack, seeds=200, calls={"hks_str2number": "i:sqx"}),
    L("GetChallenges"),

    # always the same
    *(L(n, seeds=10) for n in ("CheckNetConnection", "CanPauseZombiesGame", "GetMinimumContentMapPacks", "ECACImport_ShouldShow", "GetDLC0PublisherOfferId",
                               "GetWiiuControllerType", "CreateQRCode", "StreamTouchWeaponTextures", "StreamSetCustomClass", "GetConsoleProfiles")),
]
