"""lui/lui_cod_functions.cpp, Store MP: more of the Engine functions the LUI menus call, with test_lui_functions.py's
parts."""
import struct

import test_bg_unlockables as U
from test_bg_unlockables import S, log, put, reg, text
from test_live_stats_store import R8, RCX, RDX, also, bools, dvars
from test_lui_functions import (A, CG0, CG_THERE, CGAME, DEMO, IS_NUMBER, ITEM, L, LOOKS, PRIVILEGE, XUID, camera, clients, filled, modes, names,
                                parties, some, stack, unlock_items, users, words)

PADS, SESSION_USERS, TWITCH, TWITTER, STRING_OFFSETS = 0x14420D5A0, 0x143044C28, 0x142FF2BC0, 0x14304F7B0, 0x142D01C34
WITH_CLASSES = {"seeds": 100}


def pads(w, rnd):
    clients(w, rnd)
    for i in range(3):
        w.write(PADS + 0x7C * i, bytes([rnd.choice((0, 1, 1))]))


def players(w, rnd):
    """The server session's users"""
    for i in range(18):
        w.write(SESSION_USERS + 0x48 * i, bytes([rnd.choice((0, 1, 1))]))
        w.u64(SESSION_USERS + 0x48 * i + 8, rnd.choice((0, 77, 1 << 60, (1 << 64) - 1)))


def accounts(at, size, status, values, filled_at):
    """The users' accounts at a service: whose it is, its status, and what has to be there"""
    def more(w, rnd):
        users(w, rnd)
        for i in range(2):
            w.u64(at + size * i, 0x900000000 + rnd.choice((i, i, i, 5)))
            w.u32(at + size * i + status, rnd.choice(values))
            for a in filled_at:
                w.u64(at + size * i + a, rnd.choice((0, 0x41, 0x41, 0x41)))
    return more


def gun_levels(w, rnd):
    unlock_items(w, rnd)
    for i in range(1024):
        w.write(0x1443BCAFC + 8 * i, bytes(rnd.randrange(256) for _ in range(8)) if i < 40 else b"")
    for i in range(12):
        at = U.ITEMS + 8 + 0x98 * i
        w.write(at + 0x34, bytes([rnd.choice((0, 1, 2, 5, 30))]))
        w.write(at + 0x3A, bytes(rnd.choice((0, 3, 0xFF)) for _ in range(30)))
        w.write(at + 0x58, struct.pack("<30H", *(rnd.randrange(40) for _ in range(30))))
        w.u32(at + 0x14, rnd.choice((-1, 0, 5, 36, 37, 38, 39, 40, 43, 44)) & 0xFFFFFFFF)
        w.u32(at + 0x18, rnd.choice((-1, 0, 5, 19, 20)) & 0xFFFFFFFF)


def item_names(w, rnd):
    gun_levels(w, rnd)
    names(0x140D2E7B0, 20)(w, rnd)
    names(0x140D2E920, 44)(w, rnd)


def weapons(w, rnd):
    for i in range(256):
        w.u64(0x14265D3B0 + 8 * i, A + 0x20 * (i % 4))
    for i in range(4):
        w.u64(A + 0x20 * i + 0x10, 0 if rnd.random() < 0.2 else A + 0x1000 * (i + 1))
        w.u32(A + 0x1000 * (i + 1) + 0x574, rnd.choice((0, 30, 240)))


def emblems(w, rnd):
    w.u64(U.EMBLEM_SET, U.EMBLEMS)
    w.u32(U.EMBLEMS + 0x4A0, rnd.choice((0, 1, 3, 7)))
    w.u32(U.EMBLEMS + 0x13170, rnd.choice((0, 1, 3, 7)))
    w.u32(U.EMBLEMS + 0xC4A8, rnd.choice((0, 3, 8)))
    for i in range(8):
        w.u64(U.EMBLEMS + 0xC4B0 + 0x30 * i, A + 8 * i)
    names(A, 9)(w, rnd)
    w.u64(0x1443AF1E0, A + 0x40)


def lobby_players(w, rnd):
    """Which member we are, and whether that one is on the way to another team"""
    users(w, rnd)
    parties(w, rnd)
    for i in range(18):
        at = 0x142D72DE0 + 0x210 + 0x148 * i
        w.u64(at + 0x38, 0x900000000 + rnd.choice((0, 0, 1, 7)) if rnd.random() < 0.4 else 12)
        w.write(at + 0xF8, struct.pack("<2i", rnd.randrange(3), rnd.randrange(3)))


def objectives(w, rnd):
    CG0(w, rnd)
    for i in range(32):
        w.write(CGAME + 0x48694 + 0x30 * i + 0x10, struct.pack("<h", rnd.choice((0, 5, 1021, 1022, 1023, -1))))


def objective_names(w, rnd):
    CG_THERE(w, rnd)
    for i in range(32):
        at = CGAME + 0x48694 + 0x30 * i
        w.u32(at, rnd.choice((0, 1, 2)))
        w.write(at + 0x22, struct.pack("<H", i))
        w.u32(STRING_OFFSETS + 4 * i, 0x20 * rnd.randrange(4))
    for i in range(4):
        w.write(0x142D06C3C + 0x20 * i, (b"objective %d" % i if i else b"") + b"\0")


def jammed(w, rnd):
    CG_THERE(w, rnd)
    w.u32(CGAME + 0x480C0, rnd.choice((0, 0, 0x40, 0xFFFFFFFF, 0xFFFFFFBF)))


def error_text(w, rnd):
    w.write(0x1443C56E0, b"x" * rnd.choice((0, 5, 0x3FF0, 0x3FF5, 0x3FF6, 0x3FF8, 0x3FFD)) + b"\0")


def player_name(mu):
    """CL_GetClientName(client, index, name, size, ..), CL_GetClientClanName(client, index, name, size)"""
    size = reg(mu, U.R9) & 0xFFFFFFFF
    put(reg(mu, R8), (b"[TAG]a name" * 4)[:S["rnd"].randrange(size)] + b"\0")
    return 1


def languages(w, rnd):
    dvars(0x142121178)(w, rnd)
    if rnd.random() < 0.5:
        w.u32(U.DVARS + 0x118, 6)
        w.u64(U.DVARS + 0x120, rnd.choice((0, 3, 14, 15, 16, 0xFFFFFFFF)))
    for i in range(16):
        w.u64(0x140A6AA20 + 0x18 * i, 0 if rnd.random() < 0.2 else U.STRINGS + 0x20 * i)
        w.write(U.STRINGS + 0x20 * i, b"language %d\0" % i)


TOUCH = {"calls": {"lua_touserdata": "q:qi"}, "fakes": {"lua_touserdata": lambda mu: S["rnd"].choice((0, 0x1234, 1 << 40))}}
NAMES = {"more": CG_THERE, "ints": (0, 1, 2)}

CASES = [
    # classes and items
    L("WeaponGroupHasNewItem", **LOOKS),
    L("GetLoadoutSlotForItem", more=item_names, ints=ITEM, **WITH_CLASSES),
    L("GetItemGroupName", more=item_names, ints=ITEM, **WITH_CLASSES),
    L("GetMaxAmmoForItem", more=weapons, calls={"BG_GetWeaponForName": "i:ti", "BG_UnlockablesGetColStringForItemIndex": "s:ii"},
      fakes={"BG_GetWeaponForName": some(0, 1, 2, 3, 0x1203)}),
    L("GetItemAttachment", more=gun_levels, ints=ITEM, seeds=200),
    *(L(n, more=gun_levels, ints=ITEM[:12] + (-1, 256), seeds=120) for n in ("GetItemAttachmentXP", "GetItemAttachmentRank", "GetItemAttachmentReward")),
    L("IsBonusCardInSet", more=gun_levels, ints=(-1, 0, 1, 2, 3, 5, 7, 8), seeds=200, fakes={"BG_UnlockablesGetItemIndexFromRef": some(0xFFFFFFFF, *range(12))}),
    # 1406C4B70: the test of the slot against the names' count, which the three slots pass
    L("GetCardSet", more=names(0x140D2E920, 44), fakes={"BG_UnlockablesGetLocalEquippedItemInSlot": some(0, 0xFFFFFFFF, 1, 9)}),
    L("IsAnyEmblemIconNew", more=emblems, calls={"BG_EmblemsIsIconNew": "b:ih"}, fakes={"BG_EmblemsIsIconNew": some(0, 0, 0, 1)}),
    L("IsAnyEmblemBackgroundNew", more=emblems, calls={"BG_EmblemsIsBackgroundNew": "b:ih"}, fakes={"BG_EmblemsIsBackgroundNew": some(0, 0, 0, 1)}),
    L("GetBackingImageNameById", more=emblems, ints=(-1, 0, 1, 2, 3, 7, 8, 0x10001, 0x8000)),

    # the party, leagues
    L("SetLeagueTeamName", base=stack, **XUID),
    L("GetLeagueLockedDescription", keep=("Com_sprintf",)),
    L("FetchAllInfoForTeamInLeague", **XUID),
    L("LocalPlayerIsCyclingTeams", more=lobby_players, ints=(0, 0, 1), seeds=200),
    L("PartyLockedIn", more=also(parties, modes, bools(0x140E63048)), seeds=300),
    L("PartyGetPlayerCount", more=parties, seeds=100),
    L("PartyGetMaxPlayerCount", more=also(parties, dvars(0x140E631E8)), seeds=100),
    L("PartyGetMaxLocalPlayerCount", more=also(parties, dvars(0x140E630B0)), seeds=100),
    L("PartyGetTeamMemberCount", more=parties, seeds=100),

    # the match, input, the menus
    L("AddKeyCatcherSubscriber", more=also(clients, filled(0x1443C54F8 - 0x24, 0xA0)), ints=(0, 0, 0, 1)),
    L("GetLocalClientNum", more=pads, ints=(0, 0, 1, 2)),
    L("IsControllerUsed", more=pads, ints=(0, 0, 1, 2), seeds=100),
    L("CommitProfileChanges", more=clients, **IS_NUMBER),
    L("GetMaxUserPlayerCount", more=clients, **IS_NUMBER),
    L("OpenOldMenu", more=clients, **IS_NUMBER),
    L("GetUserSafeArea", more=also(clients, filled(0x142CC0650, 0x40)), calls={"GamerProfile_GetInt": "i:ii"}, fakes={"GamerProfile_GetInt": some(0x3F800000, 0x3F666666, 0)}),
    L("GetCustomElementScrollSpeed", more=dvars(0x142155CF0), **LOOKS),
    L("GetLanguage", more=languages, seeds=100),
    L("GetNumTextLines", **{**TOUCH, "calls": {**TOUCH["calls"], "UI_GetNumTextLines": "i:xsqff"}}),
    # 1406D0919: I_strncpyz's test for no source, after the text's length was counted
    L("AddToErrorString", more=error_text, seeds=200, strings=("", "an error", "y" * 40)),
    L("SetUI3DWindows"),
    L("SelectWeapon", more=jammed, ints=(0, 1, 2, 77, 255, 256, 0x1203)),
    *(L(n, more=CG0, ints=(0, 1, 2, 31), seeds=100) for n in (
        "SetObjectiveIgnoreEntity", "SetObjectiveRotateWithEntity", "SetObjectiveClipToMap", "SetObjectiveColorMaterialInCode", "SetObjectiveStencilToPartialMap")),
    # 1406C3509: no snapshot, which it doesn't test for (B0881)
    L("GetObjectiveName", more=objective_names, ints=range(32), seeds=100),
    L("GetObjectiveEntity", more=objectives, ints=range(32), seeds=200),
    L("GetObjectivePosition", more=CG0, ints=range(32), seeds=100),
    L("GetObjectiveProgress", more=CG0, ints=range(32), seeds=100),
    L("ObjectiveIsPlayerUsing", more=CG0, ints=range(18), seeds=100),
    L("SetSceneFilterConstant", more=CG0, ints=(-1, 0, 1, 7, 8, 15, 16), seeds=200),
    L("EnableSceneFilter", more=CG0, ints=(-1, 0, 1, 7, 8), seeds=200, **TOUCH),
    *(L(n, **NAMES, calls={"CL_GetClientName": "i:iixib"}, fakes={"CL_GetClientName": player_name}) for n in ("GetPlayerName", "GetFullPlayerName", "GetSpectatingPlayerName")),
    *(L(n, **NAMES, calls={"CL_GetClientClanName": "i:iixi"}, fakes={"CL_GetClientClanName": player_name}) for n in ("GetClanTag", "GetSpectatingClanTag")),

    # the online services
    L("CanLivestream", more=also(words(0x14430B458, values=(0, 2, 40, 100000)), dvars(0x1421E1BB8)), seeds=100),
    L("IsTwitchAccountChecked", more=also(accounts(TWITCH, 0x530, 0x520, (4, 5, 6, 7), ()), bools(0x141EF85C0)), ints=(0, 1), seeds=200),
    L("IsTwitchAccountRegistered", more=also(accounts(TWITCH, 0x530, 0x520, (5, 6, 6, 6), (8, 0x18)), bools(0x141EF85C0)), ints=(0, 1), seeds=300),
    L("IsTwitterAccountChecked", more=also(accounts(TWITTER, 0xA8, 0x98, (1, 2, 3, 4), ()), bools(0x1425A2FE0)), ints=(0, 1), seeds=200),
    L("IsTwitterAccountRegistered", more=also(accounts(TWITTER, 0xA8, 0x98, (3, 2, 2, 2), (0x10,)), bools(0x1425A2FE0)), ints=(0, 1), seeds=300),
    L("IsPlayerEliteFounder", seeds=200),
    L("CheckAccountNameForEliteAccount", **LOOKS),
    L("CheckPasswordForEliteAccount", base=stack, seeds=300),
    L("ERegPopup_ShouldShow", **IS_NUMBER),
    L("PlatformSupportsAutoFill", **IS_NUMBER),
    L("PlayerRequestedAutoFill", **IS_NUMBER),
    L("ELaunchAppSearch", **IS_NUMBER),
    L("HasMTX", **{**IS_NUMBER, "calls": {**IS_NUMBER["calls"], "HasMTX": "b:i"}}),
    *(L(n, **IS_NUMBER) for n in ("IsMTXHidden", "SkipMTXItem", "IsMTXAvailable")),
    L("GetRecentChallenges", **LOOKS),
    L("IsPlayerMuteToggled", more=players, ints=range(18), calls={"CL_IsPlayerMuted": "i:xq"}, fakes={"CL_IsPlayerMuted": some(0, 1, 2, 3, 4, 5)}, seeds=100),
    L("GetMatchScoreboardClientXuid", more=players, ints=range(18), calls={"hksi_lua_pushlstring": "v:qsq"}, keep=("Com_sprintf",)),
]
