"""lui/lui_cod_functions.cpp, Store MP: the Engine functions the LUI menus call, with test_bg_unlockables.py's parts.

Each takes the Lua state. What it reads of its arguments (lua_tointeger, lua_tostring, ..) is replaced by made-up values,
and what it calls is compared with its arguments; what it leaves for Lua is on the value stack, which is memory that is
compared. `L` makes the case; the few that read the stack's arguments themselves (lua_isnumber, lua_gettop inline) get
one from `stack`.
"""
import functools
import random
import struct

from unicorn import x86_const as X

import test_bg_unlockables as U
from auto import POOL
from harness import OBJECTS
from test_bg_unlockables import LUA, LUASTACK, S, case, log, put, reg, text
from test_live_stats_store import R8, R9, RCX, RDX, TIME, also, bools, dvars

LOBBY, PARTY, STATIC_CLIENTS, CLIENT_UI, SESSION_MODES, GAME_MODES, USERS, DEMO, CG = (
    0x142D72DE0, 0x142D66F70, 0x141EF91E0, 0x140E61790, 0x143ED9A14, 0x143ED8224, 0x143051578, 0x1425A3308, 0x140E53A20)
NUMBERS = OBJECTS + 0x160000  # Lua's string values
A = OBJECTS + 0x1D0000        # where other made-up structures are placed
CGAME, SNAP = OBJECTS + 0x110000, OBJECTS + 0x1A0000  # the client game's state and its snapshot
some = lambda *values: lambda mu: S["rnd"].choice(values)


def state(w, rnd):
    w.write(LUA + 0x48, struct.pack("<QQ", LUASTACK + 0x100, LUASTACK))
    w.write(LUASTACK, bytes(rnd.randrange(256) for _ in range(0x180)))


def stack(w, rnd):
    """The state with its arguments on the stack: none to three, each a number, a string or something else"""
    state(w, rnd)
    count = rnd.choice((0, 1, 1, 1, 1, 2, 2, 3))
    w.write(LUA + 0x48, struct.pack("<QQ", LUASTACK + 0x10 * count, LUASTACK))
    for i, t in enumerate((b"12", b"x", b"")):
        w.write(NUMBERS + 0x40 * i, struct.pack("<QQI", 0, len(t) | 1 << 62, 0) + t + b"\0")
    for i in range(count):
        kind = rnd.choice((3, 3, 4, 4, 4, 1, 0, 5))
        value = NUMBERS + 0x40 * rnd.randrange(3) if kind == 4 else struct.unpack("<I", struct.pack("<f", rnd.randrange(9)))[0]
        w.write(LUASTACK + 0x10 * i, struct.pack("<IIQ", kind | rnd.randrange(4) << 4, 0, value))


def L(name, more=None, ints=None, seeds=40, fakes=None, base=state, lib=True, **kw):
    """The case of one function; ints: what lua_tointeger can return where any number won't do"""
    fakes = dict(fakes or {})
    if ints is not None:
        fakes["lua_tointeger"] = some(*ints)
    if name.startswith(("SessionMode", "GameMode")):
        fakes["Com_Error"] = no_return
    kw.setdefault("strings", (None, "", "mp_dockside", "12", "-7", "9223372036854775807"))
    return case(f"LUI_CoD_LuaCall_{name}{'@LUI' if lib else ''}", more=also(base, more) if more else base, inputs=lambda rnd, a: [("q", LUA)],
                seeds=seeds, fakes=fakes, **kw)


def no_return(mu):
    """Com_Error: the call ends here in both runs, so there is no result to compare"""
    mu.reg_write(X.UC_X86_REG_RAX, 0)
    S["w"].m.end_call()


def atoi64(m, mu):
    digits = text(mu, reg(mu, RCX))
    mu.reg_write(X.UC_X86_REG_RAX, int(digits) & 0xFFFFFFFFFFFFFFFF if digits.lstrip(b"-").isdigit() else 0)


XUID = {"imports": {"api-ms-win-crt-convert-l1-1-0.dll!_atoi64": (atoi64, 0)}, "strings": ("", "12", "-7", "77", "9223372036854775807")}


def words(*addresses, values=(0, 0, 1, 1, 2)):
    return lambda w, rnd: [w.u32(a, rnd.choice(values)) for a in addresses]


def flags(*addresses):
    return lambda w, rnd: [w.write(a, bytes([rnd.randrange(2)])) for a in addresses]


def parties(w, rnd):
    """The lobby and the party: whether we are in them and host them, their timers, flags and members"""
    for party in (LOBBY, PARTY):
        w.write(party + 0xA08C, struct.pack("<4i", rnd.choice((0, 1, 1, 256)), rnd.choice((0, 0, 1)), rnd.choice((0, 1, 1, 1)), rnd.choice((0, 1, 1, 1, 1, 2))))
        w.write(party + 0xA110, struct.pack("<6i", *(rnd.choice((-1, 0, 0, 5)) for _ in "abcdef")))
        w.write(party + 0xA128, bytes([rnd.choice((0, 4, 6, 0x10, 0x13, 0x14, 0x20, 0x23, 0x30))]))
        w.write(party + 0xA038 + 0x14, struct.pack("<i", rnd.randrange(12)))
        w.write(party + 0xA060, bytes(rnd.randrange(2) for _ in range(7)))
        w.write(party + 0x9F38 + 0x70, struct.pack("<iBxxxIB", rnd.randrange(19), 0, 0, rnd.randrange(2)))
        few = rnd.random() < 0.5
        for i in range(19):
            w.write(party + 0x210 + 0x148 * i, bytes([rnd.choice((0, 2) if few else (0, 2, 3, 5))]))
            w.write(party + 0x210 + 0x148 * i + 0x30, struct.pack("<iiQ", rnd.choice((0, 1, 2, 7)), rnd.choice((0, 1, 1, 1, 1, 2, -1)), rnd.choice((12, 77, 1 << 62))))


def one_strict(w, rnd):
    """The party, often with a single member, whose connection may be strict"""
    parties(w, rnd)
    if rnd.random() < 0.6:
        one = rnd.choice((0, 1, 17))
        for i in range(18):
            w.write(PARTY + 0x210 + 0x148 * i, bytes([rnd.choice((2, 3, 3)) if i == one else 0]))
            w.u32(PARTY + 0x210 + 0x148 * i + 0x30, rnd.choice((1, 2, 2)))


def modes(w, rnd):
    w.u32(SESSION_MODES, rnd.choice((rnd.randrange(32), 4, 4, 0x80000000, 0xFFFFFFFF)))
    w.u32(GAME_MODES, rnd.choice((rnd.randrange(128), 0x80000000, 0xFFFFFFFF)))
    w.write(0x141EF8674, bytes(int(rnd.random() < 0.15) for _ in "ab"))


def clients(w, rnd):
    w.u32(0x140A53D88, 0)
    w.write(STATIC_CLIENTS, struct.pack("<6i", rnd.randrange(4), rnd.choice((0, 0, 0, 1)), rnd.choice((0, 0, 0, 1)), 0, 0, rnd.randrange(4)))
    w.write(CLIENT_UI, struct.pack("<I5i", rnd.getrandbits(32), 0, 0, 0, rnd.choice((0, 0, 1, 2)), 0))


def users(w, rnd):
    clients(w, rnd)
    for i in (-1, 0, 1):
        w.u32(USERS + 0x1170 * i, rnd.choice((0, 1, 2, 0xFFFFFFFF)))
        w.u64(USERS + 0x1170 * i + 0x1140, 0x900000000 + i)


def cgame(none=0.15, nosnap=0.15):
    """The client game's state, which may not be there yet or have no snapshot"""
    def more(w, rnd):
        clients(w, rnd)
        w.u64(CG, 0 if rnd.random() < none else CGAME)
        for at, size in ((CGAME, 0x40), (CGAME + 0x48084, 0x600), (CGAME + 0x48694, 0x600), (CGAME + 0x6A640, 0x800), (CGAME + 0x6B810, 0x20), (CGAME + 0x83C70, 0x20), (SNAP, 0x200)):
            w.write(at, bytes(rnd.choice((0, 0, rnd.randrange(256))) for _ in range(size)))
        w.u32(CGAME, rnd.randrange(18))
        w.u32(CGAME + 0x48248, rnd.choice((rnd.randrange(18), 0xFFFFFFFF, 17, 18, 0x7FFFFFFF)))
        w.u64(CGAME + 0x30, 0 if rnd.random() < nosnap else SNAP)
        w.u32(SNAP + 0x14, rnd.choice((0, 5, 9, 10, 0xFFFFFFFF)))
        w.u32(SNAP + 0x1B0, rnd.randrange(18))
        for i in range(-1, 18):
            w.u32(CGAME + 0x6B9B4 + 0x870 * i, rnd.choice((0, 1, 2, 9, 9)))
        w.write(DEMO, struct.pack("<iB", rnd.choice((0, 1, 2, 2)), rnd.randrange(8)))
    return more


CG0, CG_THERE = cgame(), cgame(0, 0)
ITEM = tuple(range(12)) + (-1, 255, 256, 300)


def unlock_items(w, rnd):
    for i in range(-1, 257):
        at = U.ITEMS + 8 + 0x98 * i
        if i < 12 or i > 254:
            w.write(at, bytes(rnd.randrange(256) for _ in range(0x98)))
            w.write(at + 0xB, bytes([rnd.choice((4, 4, 4, 5, 0, 1, 0xFC))]))


def filled(address, size):
    return lambda w, rnd: w.write(address, bytes(rnd.randrange(256) for _ in range(size)))


def names(address, count):
    """A table of names, some missing"""
    def more(w, rnd):
        for i in range(count):
            w.u64(address + 8 * i, 0 if rnd.random() < 0.2 else U.STRINGS + 0x20 * (i % 8))
        for i in range(8):
            w.write(U.STRINGS + 0x20 * i, (b"name %d" % i if i else b"") + b"\0")
    return more


def value_out(offset_register, *values):
    """A callee that leaves a number where its argument points, and returns a string"""
    def fake(mu):
        put(reg(mu, offset_register), struct.pack("<i", S["rnd"].choice(values)))
        return S["rnd"].choice((0, U.STRINGS + 0x20, U.STRINGS + 0x40, U.STRINGS))
    return fake


def reason(mu):
    """Live_CheckPrivilege(user, privilege, reason): leaves the reason, or nothing"""
    if S["rnd"].random() < 0.8:
        put(reg(mu, R8), struct.pack("<i", S["rnd"].choice((0, 0, 1, -1))))
    return S["rnd"].randrange(2)


def groups(mu):
    put(reg(mu, RDX), S["rnd"].choice((b"", b"1,2,3", b"x" * 300)) + b"\0")


def season(mu):
    at = S["rnd"].choice((0, A, A + 0x10))
    return at


def seasons(w, rnd):
    names(A + 8, 3)(w, rnd)


def color(mu):
    if S["rnd"].random() < 0.2:
        return 0
    put(reg(mu, RDX), struct.pack("<4f", 0.25, 0.5, S["rnd"].random(), 1))
    return 1


def table_asset(mu):
    put(reg(mu, RDX), struct.pack("<Q", S["rnd"].choice((0, U.TABLE, U.TABLE))))


def variant(mu):
    """Dvar_SetVariant(dvar, value, source): the value is on the caller's stack"""
    log(mu.mem_read(reg(mu, RDX), 16))


def weapons(w, rnd):
    for i in range(256):
        w.u64(0x14265D3B0 + 8 * i, A + 0x20 * (i % 4))
    for i in range(4):
        w.u64(A + 0x20 * i + 0x10, A + 0x1000 * (i + 1))
        w.u32(A + 0x1000 * (i + 1) + 100, rnd.choice((0, 0, 1, 256)))


def youtube(w, rnd):
    users(w, rnd)
    for i in range(2):
        w.write(0x142FF49F0 + 0x18E8 * i, struct.pack("<Qi", 0x900000000 + rnd.choice((i, i, i, 5)), rnd.choice((5, 6, 7, 7, 7, 8))))
        w.write(0x142FF49F0 + 0x18E8 * i + 0x18E0, bytes([rnd.randrange(2)]))


def camera(w, rnd):
    w.u64(0x1441FC9E8, rnd.choice((0, A, A)))
    w.u64(0x1441FC9F0, rnd.choice((0, A, 1 << 32)))
    w.u32(A + 0x48, rnd.choice((-1, 0, 1, 2)) & 0xFFFFFFFF)


DVAR = "?Dvar_FindMalleableVar@@YAPEAUdvar_t@@PEBD@Z"
PRIVILEGE = {"calls": {"Live_CheckPrivilege": "b:xix"}, "fakes": {"Live_CheckPrivilege": reason}}
STRING = some(0, U.STRINGS, U.STRINGS + 0x20, U.STRINGS + 0x40)  # of the names()
LOOKS = {"base": stack, "seeds": 120}
IS_NUMBER = {**LOOKS, "calls": {"hks_str2number": "i:sqx"}}  # the number itself goes to the caller's stack

CASES = [
    # the party and the lobby
    *(L(n, more=also(parties, modes), seeds=120) for n in (
        "PartyShowTeams", "PartyIsPostGame", "PartyHostToggleStart", "PartyHostIsReadyToStart", "PartyGetHostUIState", "PartyIsReadyToStart",
        "PartyIsWaiting", "PartyConnectingToDedicated", "PartyHostFullyAwake", "IsPartyLobbyRunning", "IsGameLobbyRunning", "IsJoiningAnotherParty")),
    L("IsMatchMakingImpactedDueToParty", more=one_strict, seeds=200),
    L("LocalPlayerPartyNextTeam", calls={"Party_SendChangeTeamMsg": "v:ixb"}),
    L("LocalPlayerPartyPrevTeam", calls={"Party_SendChangeTeamMsg": "v:ixb"}),
    L("PartyHostReassignTeams", more=parties, calls={"PartyHost_ReassignTeams": "v:x"}),
    L("PartyGetMemberCount", more=parties),
    L("PartySetMaxPlayerCount", more=parties),
    L("PartySetMaxLocalPlayerCount", more=parties),
    L("PartyHostSetUIState", more=parties, seeds=120, calls={"PartyHost_GamestateChanged": "v:qx"}),
    L("PartyHostClearUIState", more=parties, seeds=120, calls={"PartyHost_GamestateChanged": "v:qx"}),
    L("PartyShowTruePlayerInfo", ints=(-1, 0, 3)),
    L("IsXuidPrivatePartyHost", more=parties, seeds=120, **XUID),
    L("GetGameLobbyStatus", more=names(A, 8), calls={"Party_GetStatus": "s:xx"}, fakes={"Party_GetStatus": value_out(RDX, -1, 0, 30)}),
    L("SearchTime", more=words(0x142D82F60, U.ITEMS - 0x10, values=(0, 0x65000000)), **{"imports": TIME}),
    L("SessionModeResetModes", more=modes),
    L("GameModeResetModes", more=modes),
    *(L(n, more=modes, ints=tuple(range(8)) + (31, 32, 34, -1), seeds=120) for n in (
        "SessionModeIsMode", "GameModeIsMode", "SessionModeSetOnlineGame", "SessionModeSetSystemLink", "SessionModeSetOffline", "SessionModeSetPrivate",
        "GameModeSetMode")),
    L("SetGametype"),
    L("GetPlaylistID"),
    L("SetPlaylistID", more=clients),
    L("GetPlaylistSuperCategories"),
    L("GetPlaylists", **LOOKS),
    L("GetPlaylistCategories", **LOOKS),
    L("IsPlaylistLocked"),
    L("GetPlaylistName"),
    L("GetPlaylistDesc", calls={"Playlist_GetPlaylistDescription": "s:xi"}),
    L("GetDesiredContentMapPacks"),
    L("GetLeagueStats"),
    L("GetLeagueTeams"),
    L("FetchLeagueTeamSubdivisionInfos", **XUID),
    L("FetchLeagueTeams", **XUID),
    L("GetCachedLeagueTeamInfo", **XUID),
    L("GetLeagueSeasonHistory", **XUID),
    L("GetLeagueSeasonDate", strings=("June", "", "x" * 40), keep=("Com_sprintf",)),
    L("GetLeagueSeasonName", more=seasons, fakes={"League_GetSeasonInfo": season}),
    L("LeagueIsPreSeason", more=bools(0x141EF8570), calls={"League_GetActiveSeason": "q:i"}, fakes={"League_GetActiveSeason": season}, seeds=100),

    # classes, items, attachments, weapon options, game type settings
    *(L(n) for n in ("GetClassItem", "IsItemNew", "SetItemAsOld", "GetUnlockablesBySlotName", "GetUnlockablesByGroupName", "PurchaseItem",
                     "GetClassIndexFromName", "IsAttachmentNew", "IsWeaponOptionNew", "PermanentlyUnlockItem", "GetCustomClassCount",
                     "BeginEditingPresetClass", "StopEditingPresetClass", "SetItemIndexRestricted", "SetAttachmentIndexRestricted")),
    L("GetUsedAllocation", calls={**U.ROOT_CALLS, "BG_UnlockablesGetUsedAllocation": "i:xi"},
      fakes={"BG_UnlockablesGetLocalCACRoot": U.cac_root, "BG_UnlockablesGetUsedAllocation": lambda mu: (log(mu.mem_read(reg(mu, RCX), 16)), 3)[1]}),
    *(L(n, more=unlock_items, ints=ITEM, seeds=120) for n in ("GetNumAttachments", "GetItemSortKey", "ItemIndexValid")),
    L("GetNumWeaponOptions", more=filled(U.OPTION_COUNTS, 0x18), ints=(-1, 0, 1, 2, 3, 4, 5, 6, 7)),
    L("GetDefaultClassName", more=names(0x140D2E850, 16), ints=range(6)),
    L("GetEmblemBackgroundId", more=filled(0x140A5DB5C, 2)),
    L("GetClanTagFeatureCount", **IS_NUMBER),
    L("GetCurrentClassSetIndex", more=bools(0x1425A1F08), seeds=100),
    L("SetCurrentClassSetIndex", more=bools(0x1425A1F08), seeds=100),
    L("GetGametypeSettings", fakes={"lua_newuserdata": lambda mu: A}),
    L("SetGametypeSetting", fakes={"Com_GametypeSettings_GetDDLMemberTypeForSetting": some(0xFFFFFFFF, 0, 2, 4, 5, 6, 7)}),
    L("AreGametypeSettingsDirty", more=filled(0x143F011E8, 1)),
    L("IsItemIndexRestricted", **LOOKS),
    L("IsAttachmentIndexRestricted", **LOOKS),

    # the match, demos, dvars, input, the menus
    L("LastInput_Gamepad", more=clients),
    L("LockInput"),
    L("SetUIActive", more=filled(0x1443C54F8, 0x90), ints=(0, 1, 2)),
    L("BlockGameFromKeyEvent", more=filled(0x1443C49E8, 8)),
    L("BlurWorld", more=filled(0x1443C54F8, 0x90), ints=(0, 1, 2)),
    L("EventProcessed", more=filled(0x1443C49E8, 8)),
    L("SetForceMouseRootFull"),
    L("GetAspectRatio", more=filled(0x142CC0650, 0x40)),
    L("IsHiDef", more=words(0x14282E5E0)),
    L("ClearError"),
    L("ClearErrorString", more=filled(0x1443C56E0, 4)),
    L("GetErrorString", more=lambda w, rnd: w.write(0x1443C56E0, rnd.choice((b"", b"an error", b"x" * 100)) + b"\0")),
    L("SaveHardwareProfile"),
    L("ApplyHardwareProfileSettings"),
    L("SyncHardwareProfileWithDvars"),
    L("SetHardwareProfileValue"),
    L("GetHardwareProfileValueAsString"),
    L("GetProfileVarInt"),
    L("SetDvar", more=filled(A, 0x80), seeds=100, fakes={DVAR: some(0, A), "_Dvar_RegisterString": lambda mu: 0}, observe={"_Dvar_RegisterString": "ssi"}),
    L("ResetDvar", more=filled(A, 0x80), fakes={DVAR: some(0, A), "Dvar_SetVariant": variant}, calls={"Dvar_SetVariant": "v:qxi"}, seeds=100),
    L("SetCustomElementScrollSpeed", **IS_NUMBER),
    L("PlaySound", more=clients),
    L("SetActiveMenu", more=clients, ints=(0, 1, 2)),
    L("StartServer", more=clients, ints=(0, 1, 2)),
    L("ServerListJoinServer", more=clients, ints=(0, 1, 2), calls={"UI_JoinServer": "v:ixi"}),
    L("ServerListGetServers"),
    L("ServerListRefreshFilter", more=clients, ints=(0, 1, 2)),
    L("ServerListRefreshServers", more=clients, ints=(0, 1, 2)),
    L("ServerListStopRefresh", more=also(words(0x14213CD6C), dvars(0x142155CF8))),
    L("GetMatchmakingProgress"),
    L("GetTableRowCount", more=U.table, calls={"StringTable_GetAsset": "v:sx"}, fakes={"StringTable_GetAsset": table_asset}),
    L("GetGametypeName"),
    L("GetTeamName", more=names(0x1408E3170, 11), ints=range(11)),
    L("GetFactionColor", fakes={"BG_GetFactionColor": color}, calls={"BG_GetFactionColor": "b:sx"}),
    L("IsOverheatWeapon", more=weapons),
    L("IsMigrating", more=clients),
    L("IsSplitscreen", more=dvars(0x1427E6E50)),
    L("GetActiveLocalClientsCount", more=clients),
    L("GetCountUsedAndSignedInLocalClients", more=users),
    L("IsInGame", more=also(clients, filled(CLIENT_UI - 0x458, 4))),
    L("CurrentGameTime", more=CG_THERE),
    L("InKillcam", more=CG_THERE),
    L("GetClientNum", more=CG_THERE, ints=(0, 0, 1)),
    L("GetPredictedClientNum", more=CG_THERE, ints=(0, 0, 1)),
    L("GetTeamID", more=CG_THERE, ints=(0, 0, 0, 1, 17, 18, -1), seeds=100),
    L("GetSpectatingTeamID", more=CG_THERE, seeds=100),
    *(L(n, more=CG0, seeds=120) for n in ("IsShoutcaster", "IsSpectatingActiveClient", "IsPlayerInVehicle", "IsPlayerRemoteControlling",
                                          "IsPlayerWeaponViewOnlyLinked")),
    L("GetMatchScoreboardClientCount", more=clients),
    # 1406C3489: no snapshot, which it doesn't test for (B0893): the original reads address 0 there
    L("GetObjectiveState", more=CG_THERE, ints=range(32)),
    *(L(n, more=CG0, ints=range(32), seeds=100) for n in ("GetObjectiveTeam", "GetObjectiveVisibleTeams", "GetObjectiveOwner", "GetObjectiveGamemodeFlags")),
    L("ClearObjectiveIcon", more=CG0, ints=(0, 1, 2, 31), seeds=100),
    L("DisableSceneFilter", more=CG0, ints=(-1, 0, 1, 7, 8, 9), seeds=100),
    L("IsDemoShoutcaster", more=CG0),
    L("IsDemoStreamingFinished"),
    L("IsCinematicPreloading"),

    # the online services
    L("GetRank"),
    L("IsLivestreamEnabled", more=filled(0x1441FC3CA, 1)),
    L("LivestreamDisableAsync"),
    L("LivestreamStartCapture"),
    L("LivestreamStopCaptureAsync"),
    L("Url_Load_Init"),
    L("Url_Load_Destroy"),
    L("Url_Load_Jpeg"),
    L("YouTube_Get"),
    *(L(n, more=youtube, ints=(0, 0, 1), seeds=120) for n in ("IsYouTubeAccountChecked", "IsYouTubeAccountRegistered")),
    L("TwitterPost"),
    L("WebM_camera_IsAvailable", more=camera),
    L("WebM_camera_IsEnabled", more=camera),
    L("WebM_camera_Enable"),
    L("HasMPPrivileges", **PRIVILEGE),
    L("IsChatRestricted", more=users, ints=(0, 1, -1), **PRIVILEGE),
    L("GetFileshareData"),
    L("IsEliteAvailable"),
    L("IsEliteButtonAvailable", more=bools(0x142581790), seeds=100),
    L("GetCurrentYearForElite"),
    L("IsPlayerEliteRegistered"),
    L("EReg_PlayerRefusedOrError", **IS_NUMBER),
    L("ELaunchAppExec", **IS_NUMBER),
    L("IsFacebookLinked", **IS_NUMBER),
    L("GetVotingMenuViewCount"),
    L("ShouldShowVoting"),
    L("ShouldShowDSPPromotion"),
    L("ShouldShowGhostUpsellPopup"),
    L("SetUpsellPopupOpenTimestamp", imports=TIME),
    L("GetMOTD"),
    L("GetVotingData"),
    L("GetCodtvContent"),
    L("GetCounterValue", fakes={"LiveCounter_GetCounterIndex": some(0xFFFFFFFF, 0, 3)}, calls={"va": "s:sq"}),
    L("SetCombatRecordScreenshotInfo", **XUID),
    L("GetCombatRecordSummaryInfo", **LOOKS),
    L("GetRecentMedals"),
    L("GetRecentlyUnlockedItems"),
    L("CanViewContent"),
    L("CanViewContentFromUser", base=stack, **{**XUID, "seeds": 100}),
    L("GetDoubleXPGroups", calls={"Live_GetXPGroupsForController": "v:ix", "hksi_lua_pushlstring": "v:qsq"}, fakes={"Live_GetXPGroupsForController": groups}),
    L("GetSocialCapabilities"),
    L("TogglePlayerMute", calls={"Session_TogglePlayerMute": "v:qxi"}),
    L("SendRecordEvent", strings=("", "12", "an event")),
    L("GetGamertagForController"),
    L("GetPlayerGroupCountInt", more=flags(0x144270D80, 0x144270D81)),
    L("IsGuestByXuid", **XUID),
    L("IsFeatureBanned"),
    L("HasDLCContent"),
    L("GetPS3MTXProductIndex"),
    L("CheckDownloadStatusByOfferID"),
]
