"""client_mp/party.cpp, partyhost.cpp and partymigrate.cpp's Store functions, with auto() (its docstring has the
method) and lobbies made for them here.

Three parties are filled in for every input: g_lobbyData, g_partyData and one in the objects region, and the party an
input is given is one of them. They are made-up small numbers all over; the fields the functions test come from short
lists, so that members, hosts, addresses and xuids of one party turn up in the others and in the arguments. The command
line is a CmdArgs the thread's value table points to.
"""
import functools
import random
import re
import struct

from unicorn import x86_const as X

from auto import POOL, auto
from harness import OBJECTS, TLS_BLOCK

# the addresses below are Store MP's; Zombies' and Campaign's are shown to be the same code (tools/match/twins.py)
auto = functools.partial(auto, builds=["t6mp_msstore"])

PARTY_DATA, LOBBY_DATA, PARTY_SIZE = 0x142D66F70, 0x142D72DE0, 0xBDF0
OTHER = OBJECTS + 0x100000
SESSIONS, ADDRESS, DVARS, TEXT = (OBJECTS + o for o in (0x110000, 0x118000, 0x119000, 0x11A000))
VALUES, CMDARGS, ARGV, ARGTEXT = (OBJECTS + o for o in (0x120000, 0x121000, 0x125000, 0x126000))
CLIENTS = 0x141EF91E0  # clientGameStates[1]

XUIDS = (0, 0x1100000000000001, 0x1100000000000002, 0x2200000000000001)
# ip, port, type, localNetID, serverID: pairs that differ in one of them
ADDRESSES = ((0x0100000A, 3074, 4, 0, 0), (0x0100000A, 3074, 4, 4, 0), (0x0100000A, 3074, 4, 1, 0),
             (0x0200000A, 3074, 4, 0, 0), (0x0100000A, 3075, 4, 0, 0), (0x0100000A, 3074, 4, 0, 1),
             (0x0100007F, 28960, 2, 0, 0), (0x0100007F, 28961, 2, 0, 0), (7, 5, 0, 0, 0), (0, 0, 1, 0, 0))
MEMBERS, MEMBER_SIZE = 0x210, 0x148


def address(rnd):
    ip, port, kind, net, server = rnd.choice(ADDRESSES)
    return struct.pack("<IHxxiiHxx", ip, port, kind, net, server)


def party_data(rnd, session, fields):
    """A party: fields {offset: values} are int32s, over the ones every party gets."""
    data = bytearray(struct.pack("<I", rnd.randrange(4)) * (PARTY_SIZE // 4))
    put = lambda at, fmt, *v: struct.pack_into("<" + fmt, data, at, *v)
    put(0, "QQ", session, session + 0x1000)
    for i in range(19):
        at = MEMBERS + i * MEMBER_SIZE
        put(at, "Bxxx7i", rnd.choice((0, 1, 2, 3, 3, 4, 5, 5)), *(rnd.randrange(100) for _ in range(7)))
        for b in range(0x24, 0x2C):  # invited to isSplitscreenClient
            data[at + b] = rnd.randrange(2)
        put(at + 0x38, "Q", rnd.choice(XUIDS))
        data[at + 0x40:at + 0x46] = b"name%d\0" % (i % 10)
        data[at + 0x9C:at + 0xB0] = address(rnd)
        put(at + 0xF8, "4i", *(rnd.randrange(9) for _ in range(4)))
        put(0x1A68 + i * 0x410, "4i", *(rnd.randrange(50) for _ in range(4)))  # partyProfiles
        put(0x67A0 + i * 0xE8, "2i", rnd.randrange(4), rnd.choice((5, 7)))  # memberLeagueData
    data[0x9F38:0x9F4C] = address(rnd)  # currentHost
    data[0x9FB8:0x9FCC] = address(rnd)  # potentialHost
    put(0x9F4C, "Q", rnd.choice((0, 1, 1 << 40, -1 % (1 << 64))))  # currentHost.sessionInfo.sessionID
    put(0x9FA8, "i", rnd.choice((0, 0, 1, 2, 5, 17, 18)))
    data[0x9FB4], data[0xA02C] = rnd.randrange(2), rnd.randrange(2)  # isDedicated, potentialHost.accepted
    put(0xA08C, "4i", *(rnd.choice(c) for c in ((0, 0, 1), (0, 0, 1), (0, 1, 1), (0, 1, 1, 1, 2))))
    put(0xA0CC, "i", rnd.choice((0, 0, 1)))
    put(0xBDBC, "8Bi", *(rnd.randrange(12) for _ in range(8)), rnd.randrange(8))  # lastEntries, currentEntry
    for at, choices in fields.items():
        put(at, "i", rnd.choice(choices))
    return bytes(data)


def dvar(w, at, var, kind, value):
    data = bytearray(0x60)
    struct.pack_into("<QQ", data, 0, w.cstr("made_up"), w.cstr(""))
    struct.pack_into("<i", data, 0x18, kind)
    if kind == 1:
        data[0x20] = value
    elif kind == 2:
        struct.pack_into("<f", data, 0x20, value)
    elif kind == 8:
        struct.pack_into("<Q", data, 0x20, w.cstr(str(value)))
    elif kind == 7 and isinstance(value, str):  # an enumeration: its text, or none
        w.write(at + 0x60, struct.pack("<Q", w.cstr(value)))
        struct.pack_into("<iixxxxxxxx", data, 0x20, 0, 0)
        struct.pack_into("<iiQ", data, 0x50, 1 if value else 0, 0, at + 0x60)
    else:
        struct.pack_into("<i", data, 0x20, value)
    w.write(at, bytes(data))
    w.ptr(var, at)


S = {}


def base(fields, dvars, words, more):
    def setup(w, rnd):
        S["w"], S["rnd"], S["ticks"], S["va"] = w, random.Random(rnd.random()), 5000, 0
        for i, at in enumerate((LOBBY_DATA, PARTY_DATA, OTHER)):
            session = SESSIONS + 0x2000 * i
            w.write(at, party_data(rnd, session, fields))
            data = bytearray(rnd.randrange(3) for _ in range(0x798))
            for k in range(19):
                struct.pack_into("<Q", data, 0x68 + 0x48 * k + 8, rnd.choice(XUIDS))
            struct.pack_into("<2i", data, 0x58, rnd.randrange(12), rnd.randrange(12))
            struct.pack_into("<4i", data, 0x5C0, rnd.choice((0, 0, 1)), 0, 0, rnd.randrange(1 << 18))
            w.write(session, bytes(data))
        w.write(CLIENTS, struct.pack("<6i", rnd.randrange(4), rnd.choice((0, 0, 0, 2)), rnd.choice((0, 0, 0, 0, 1)),
                                     rnd.randrange(3), rnd.randrange(2, 5), 0))
        w.u32(0x143ED9A14, rnd.choice((0, 4, 4, 4, 12, 2, 1)))  # session modes: 4 online, 8 private
        w.u32(0x143ED8224, rnd.choice((0, 1, 2, 8, 0x20, 0x20, 0x40, 0x6A)))  # game modes
        w.write(ADDRESS, address(rnd))
        for i, (var, kinds) in enumerate(dvars.items()):
            pick = rnd.choice(kinds)
            if pick is None:
                w.ptr(var, 0)
            else:
                dvar(w, DVARS + 0x80 * i, var, *pick)
        argv = [b"command"] + [rnd.choice(options) for options in words]
        w.write(TLS_BLOCK + 0xB0, struct.pack("<Q", VALUES))
        w.write(VALUES, struct.pack("<QQQQQ", 0, 0, 0, 0, CMDARGS))
        nesting = rnd.randrange(3)
        w.u32(CMDARGS, nesting)
        w.u32(CMDARGS + 0xA8 + 4 * nesting, rnd.choice((len(argv),) * 4 + tuple(range(len(argv) + 2))))
        w.u64(CMDARGS + 0xC8 + 8 * nesting, ARGV)
        for i, word in enumerate(argv + [b"extra"]):
            if word is not None:
                w.write(ARGTEXT + 0x40 * i, word + b"\0")
            w.u64(ARGV + 8 * i, 0 if word is None else ARGTEXT + 0x40 * i)
        if more:
            more(w, rnd)
    return setup


BOOL = (None, (1, 0), (1, 1), (1, 1), (8, "0"), (8, "1"))
INT = (None, (6, 0), (6, 1), (6, 5), (1, 0), (1, 1), (2, 2.5), (8, "3"), (7, 4))
STRING = (None, (8, "mp_raid"), (8, ""), (7, "tdm"), (7, ""))
NUMBERS = (b"0", b"1", b"5", b"7", b"7", b"17", b"18", b"-1", b"123456", b"")


def ticks(m, mu):
    """timeGetTime: later at each call."""
    S["ticks"] += 7
    mu.reg_write(X.UC_X86_REG_RAX, S["ticks"])


def sleep(m, mu):
    m.observed.append(("Sleep", mu.reg_read(X.UC_X86_REG_RCX) & 0xFFFFFFFF))


IMPORTS = {"winmm.dll!timeGetTime": (ticks, 0), "kernel32.dll!Sleep": (sleep, 0)}


def printed(mu, first, fmt):
    """The text a printf-like function makes of its arguments from number `first` on (%i %d %u %x %s and the like)."""
    m, at = S["w"].m, [first - 1]

    def one(match):
        at[0] += 1
        i, kind = at[0], match[0][-1:]
        value = mu.reg_read((X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8, X.UC_X86_REG_R9)[i]) if i < 4 else \
            struct.unpack("<Q", mu.mem_read(mu.reg_read(X.UC_X86_REG_RSP) + 8 + 8 * i, 8))[0]
        if kind == b"s":
            return m.read_cstr(value) if value else b"(null)"
        return b"%x" % (value & (0xFFFFFFFFFFFFFFFF if b"ll" in match[0] else 0xFFFFFFFF))
    return re.sub(rb"%[-0-9.l]*[a-zA-Z]", one, fmt)


def va(mu):
    """va: the text, in one of its buffers (its arguments are compared through it)."""
    m = S["w"].m
    S["va"] = (S["va"] + 1) % 8
    at = TEXT + 0x400 * S["va"]
    m.program_write(at, printed(mu, 1, m.read_cstr(mu.reg_read(X.UC_X86_REG_RCX))) + b"\0")
    return at


# What the Store's callers set of some functions' arguments: its compiler left out the ones the callee's code doesn't read
# (Party_StopParty's third, PartyMigrate_ClientRead's controller, LiveTracker_WriteForAllLocalUsers' value, the
# probation check's bool, Party_JoinAttemptFailed's controller). dwCloseConnection gets a pointer to the caller's copy of an address: its contents.
AS_CALLED = {"Party_StopParty": "qb", "PartyMigrate_ClientRead": "qxq", "LiveTracker_WriteForAllLocalUsers": "i",
             "Party_JoinAttemptFailed": "qxs", "LiveStats_Probation_CheckForProbation": "ii", "dwCloseConnection": "a"}


def party(name, args="PCam", fields={}, dvars={}, words=(), more=None, seeds=200, strings=(b"reason", b"", None), **kw):
    """args: a letter each: P one of the parties, L or G always g_lobbyData or g_partyData, C a controller, a an address,
    m a message, n a member, i a small number, b a bool, s a text, l a local client or
    none, T a time, N a place for a result or none, M and E a message and an entity that `more`
    made, k a small number out of a table's range too, z a size, F a scale."""
    case = auto(name, setup=base(fields, dvars, words, more), seeds=seeds, imports=IMPORTS, **kw)
    if "va" in case.get("fakes", {}):
        case["fakes"]["va"] = va
    case["observe"] = {k: AS_CALLED.get(k, v) for k, v in case.get("observe", {}).items()}
    for i, one in enumerate(case["inputs"]):
        rnd = random.Random(f"{name} {i} arguments")
        make = {"P": lambda: ("q", rnd.choice((LOBBY_DATA, LOBBY_DATA, PARTY_DATA, PARTY_DATA, OTHER))),
                "L": lambda: ("q", LOBBY_DATA), "G": lambda: ("q", PARTY_DATA), "C": lambda: rnd.choice((0, 0, 0, 1)),
                "a": lambda: ("q", ADDRESS), "m": lambda: ("q", POOL + 0x100), "n": lambda: rnd.randrange(18),
                "i": lambda: rnd.choice((0, 0, 1, 2, 3, 5)), "b": lambda: rnd.randrange(2),
                "l": lambda: rnd.choice((0, 0, 0, 0, 0xFFFFFFFF)), "T": lambda: rnd.choice((0, 1000, 5000, 9000, rnd.randrange(12000))),
                "N": lambda: ("q", rnd.choice((POOL + 0x200, POOL + 0x200, 0))), "M": lambda: ("q", OBJECTS + 0x1D0000),
                "E": lambda: ("q", OBJECTS + 0x1C0000), "k": lambda: rnd.choice((0, 1, 2, 3, 4, 5, 7, 8, 21, 22, 30, 0xFFFFFFFF)),
                "z": lambda: rnd.choice((0, 1, 3, 12, 48)), "F": lambda: ("f", rnd.choice((1.0, 1.0, 0.5, 0.25, 2.0))),
                "0": lambda: 0, "x": lambda: ("q", rnd.choice(XUIDS)), "q": lambda: rnd.randrange(1 << 32),
                "s": lambda: (lambda t: 0 if t is None else t + b"\0")(rnd.choice(strings))}
        one["args"] = [make[c]() for c in args]
    return case


MEMBER = lambda mu: S["rnd"].choice((0, 1, 2, 5, 17, 17, 0xFFFFFFFF))
FIND = {"Party_FindMember": MEMBER}


def local_player(w, rnd):
    w.u64(0x1430526B8, rnd.choice(XUIDS))  # s_winUserData[0].xuid


def film(w, rnd):
    """A theater lobby with a session id, mostly, and a session on the server's side."""
    w.u32(0x143ED8224, rnd.choice((0x20, 0x20, 0x20, 0)))
    w.u8(0x143044BD0, rnd.randrange(2))
    for at in (LOBBY_DATA, PARTY_DATA, OTHER):
        if rnd.random() < 0.6:  # the message is from the host
            w.write(at + 0x9F38, address(random.Random(5)))
            w.write(ADDRESS, address(random.Random(5)))


def ages(w, rnd):
    """Members gone for a while, among them one from the future."""
    for at in (LOBBY_DATA, PARTY_DATA, OTHER):
        for i in range(19):
            w.u8(at + MEMBERS + i * MEMBER_SIZE, rnd.choice((0, 1, 1, 1, 3)))
            w.u32(at + MEMBERS + i * MEMBER_SIZE + 8, rnd.choice((rnd.randrange(3000), 9000, 0xFFFFFFFF)))


def full(w, rnd):
    """The first free slot anywhere, or none."""
    for at in (LOBBY_DATA, PARTY_DATA, OTHER):
        free = rnd.randrange(24)
        for i in range(19):
            w.u8(at + MEMBERS + i * MEMBER_SIZE, 0 if i == free else rnd.choice((1, 2, 3, 5)))


def playing(w, rnd):
    w.u32(0x143ED9A14, rnd.choice((4, 4, 4, 0, 12)))
    for at in (LOBBY_DATA, PARTY_DATA, OTHER):
        w.u8(at + 0xA0AC, rnd.choice((0, 1, 1)))


def hearing(w, rnd):
    """Mostly what the member's bits are already, in the session and in the party, and what it tells."""
    bits = rnd.choice((0, 5, 7))
    for k, at in enumerate((LOBBY_DATA, PARTY_DATA, OTHER)):
        w.u32(at + 0xA08C, 1)
        for i in range(18):
            w.u32(SESSIONS + 0x2000 * k + 0x90 + 0x48 * i, rnd.choice((bits, bits, 5, 7)))
            w.u32(at + MEMBERS + i * MEMBER_SIZE + 0x124, rnd.choice((bits, bits, 5, 7)))
        w.u8(at + MEMBERS + 5 * MEMBER_SIZE, 3)


def entries(w, rnd):
    for at in (LOBBY_DATA, PARTY_DATA, OTHER):
        w.write(at + 0xBDBC, bytes(rnd.choice((3, 0xFF)) for _ in range(8)))
        w.u32(at + 0xBDC4, rnd.choice((0, 1, 2, 7, 0xFFFFFFFD)))
    w.u32(0x143ED8224, rnd.choice((0, 1, 1)))


def timed_out(w, rnd):
    """Our own xuid, mostly in the session; whether a migration runs; the host's address shared by some members."""
    ours = rnd.choice(XUIDS)
    w.u64(0x1430526B8, ours)
    w.u64(0x1430526B8 + 0x1170, ours)
    w.u32(0x143C4A770, rnd.choice((0, 0, 1, 3, 4, 5)))  # s_migrateClientData.clientState
    for k, at in enumerate((LOBBY_DATA, PARTY_DATA, OTHER)):
        for i in range(19):
            w.u8(SESSIONS + 0x2000 * k + 0x68 + 0x48 * i, rnd.choice((0, 1, 1)))


def random_source(mu):
    return S["rnd"].choice((0, 7, 1 << 31, 0xFFFFFFFF))


def networks(w, rnd):
    w.u32(CLIENTS + 0x10, rnd.randrange(2))  # networkID
    w.u32(0x140A53D88, 0)                    # primaryLocalClient


def lobby_menu(w, rnd):
    w.u32(0x140E61798, rnd.choice((0, 3, 4, 10)))   # clientUIActives[0].connectionState
    w.u32(0x1425A3308, rnd.choice((0, 0, 2)))       # demo.state
    w.u32(0x14212560C, rnd.choice((0, 1, 2, 3)))    # the menu that is up


XUID_READ = {"MSG_ReadInt64": lambda mu: S["rnd"].choice(XUIDS)}



def set_variant(mu):
    """What Dvar_SetVariant is given, as the dvar's type reads it: the DvarValue is the caller's local."""
    m, var, at = S["w"].m, mu.reg_read(X.UC_X86_REG_RCX), mu.reg_read(X.UC_X86_REG_RDX)
    kind, value = struct.unpack("<i", mu.mem_read(var + 0x18, 4))[0], bytes(mu.mem_read(at, 8))
    m.observed.append(("value", m.read_cstr(struct.unpack("<Q", value)[0]) if kind == 8 else
                       value[:1] if kind == 1 else value[:4]))


def read_data(mu):
    """MSG_ReadData: made-up bytes."""
    S["w"].m.program_write(mu.reg_read(X.UC_X86_REG_RDX),
                           bytes([S["rnd"].randrange(256)]) * (mu.reg_read(X.UC_X86_REG_R8) & 0xFFFF))


def no_return(mu):
    """Com_Error, for a function with a result: the run ends here, with none."""
    mu.reg_write(X.UC_X86_REG_RAX, 0)
    S["w"].m.end_call()


def text_format(mu):
    """Com_sprintf("%s"): the text."""
    m = S["w"].m
    text = mu.reg_read(X.UC_X86_REG_R9)
    m.program_write(mu.reg_read(X.UC_X86_REG_RCX), (m.read_cstr(text) if text else b"(null)") + b"\0")
    return 1


SET_VARIANT = {"Dvar_SetVariant": set_variant}
CASES = [
    party("Party_PacketIsFromHost", "Pa", seeds=1000),
    party("Party_PacketIsFromPotentialHost", "Pa", seeds=1000),
    party("Party_GetAssignedTeam", "Px"),
    party("PartyClient_HandleLocalJoinFailed", calls={"StoreSetControllerInUse": "v:ib"}),
    party("PartyClient_HandleHeartbeat"),
    party("Party_HandleVoiceFailMsg", words=(NUMBERS,)),
    party("PartyClient_HandleEndParty", words=((b"why", b""),)),
    party("PartyClient_HandleBadLeague"),
    party("PartyClient_HandleKicked", words=((b"why", b"", None),)),
    party("PartyClient_HandleEndPartyKeepPartyTogether", words=((b"why", b""),)),
    party("Party_HandleLeagueStatsRequest", words=(NUMBERS,)),
    party("PartyClient_PartyAwakeMsg", fakes=XUID_READ),
    party("PartyClient_LeaderLeftMsg", fakes=XUID_READ),
    party("PartyClient_HandleChallengeAck"),
    party("Party_CheckGivenProbation", "PC"),
    party("Party_SetupPlayList", "Ci", dvars={0x142155DD8: BOOL, 0x142126558: STRING, 0x142155D00: STRING}, seeds=300),
    party("Party_ChoosePreviousPlaylist", "C", fields={0xBDC4: (0, 0, 1, 2, 5, 7, -3)}, calls={"PartyHost_GamestateChanged": "v:q"}),
    party("PartyHost_SetLeagueDataState", "Pnis", strings=(b"Team", b"", b"a name of more than thirty-two letters", None)),
    party("PartyHost_KickPlayer", "Pns"),
    party("PartyHost_SendGo", "PCnss", fakes={"Playlist_GetCurrentId": lambda mu: S["rnd"].randrange(50)},
          strings=(b"mp_raid", b"tdm")),
    party("PartyHost_HandleFinishedLoadingDemoMsg", fakes=FIND),
    party("PartyHost_DropPlayersToMatchSlots", "Pii", dvars={0x140E629D0: BOOL},
          fields={0xA08C: (1, 1, 0), 0xA094: (1, 1, 0), 0xA098: (1, 1, 1, 2)}),
    party("PartyHost_HandleEchoRequest", words=((b"77", b""),)),
    party("PartyHost_HandleMemberMsg", fakes=FIND, dvars={0x140E631C0: BOOL}, seeds=400),
    party("PartyHost_HandleCantHearMsg", fakes=FIND, words=(NUMBERS,)),
    party("PartyHost_HandleClientDisconnect", fakes=FIND, dvars={0x140E629D0: BOOL}, seeds=300,
          observe={"MSG_ReadString": "qxi"}),
    party("PartyHost_HandleProfileMsg", fakes=FIND, words=(NUMBERS,)),
    party("PartyHost_HandleProfilesAckMsg", fakes=FIND, seeds=300,
          words=((b"0", b"25", b"60"), (b"0", b"262143", b"-1", b"87381", b"174762"))),
    party("PartyHost_HandleProposedGamestate", fakes=FIND),
    party("PartyHost_HandleLeagueStats", fakes=FIND, seeds=400, words=((b"5", b"7"), (b"Team", b"", None))),
    party("PartyHost_HandleLeagueOutcomesAck", fakes=FIND, seeds=400, words=((b"5", b"7"), (b"Team", b"", None))),
    party("PartyHost_HandleLeagueEmblemUpdate", fakes=FIND, words=((b"99", b""),)),
    # 1401EFE6F, Sys_Milliseconds' first call, can't happen in the second of its two inlined copies
    party("PartyMigrate_RequestFindBestHost", "PC"),
    # Dvar_SetString is inlined there, and Live_CanHostServer's first argument is never set
    party("PartyMigrate_CheckBeforeContinuingToHost", "P", fields={0x10: (0, 1, 3, -6)}, dvars={0x140E63210: STRING}, fakes={**SET_VARIANT},
          calls={"PartyHost_GamestateChanged": "v:q", "Live_CanHostServer": "b:xix", "Dvar_SetVariant": "v:qxi"}),
    party("Party_FindMemberByController", "PC", seeds=300, more=local_player),
    party("Party_GetVetoCount", "Pi", more=local_player),
    party("PartyUI_CountTeamMembers", "Pi"),
    # Com_sprintf fills a buffer of the caller's, which Com_Error then gets. UI_GetPlaylistDescription's local client is
    # never set
    party("Party_CheckPlaylistRules", "C", dvars={0x140E63088: BOOL, 0x140E63120: BOOL}, strings=(b"x",),
          fakes={"Playlist_IsLocked": lambda mu: S["rnd"].choice((0, 1, 2, 3, 4, 9)), "Com_sprintf": text_format, "Com_Error": no_return},
          calls={"Com_sprintf": "i:xiss", "UI_GetPlaylistDescription": "s:xii", "Com_Error": "v:iss"}),
    # PartyProber_StartInvite's session is the caller's local, which is also copied into the party, and its fifth argument
    # is never set
    party("PartyClient_HandleReconnect", seeds=300, keep=("?0bdSecurityID", "?0bdSecurityKey"), more=lambda w, rnd: [
              w.u8(at + 0xA139, rnd.choice((0, 0, 1))) for at in (LOBBY_DATA, PARTY_DATA, OTHER)],
          fields={0xA098: (1, 1, 1, 0)}, fakes={"MSG_ReadData": read_data, "IsServerRunning": lambda mu: S["rnd"].random() < 0.2},
          calls={"MSG_ReadData": "v:qxi", "PartyProber_StartInvite": "v:qixixb"}),
    party("PartyClient_HandlePlayDemoMsg", seeds=500, keep=("?0bdSecurityID",), more=film,
          dvars={0x140E630B0: INT, 0x142155D20: STRING}, fields={0xA098: (1, 1, 1, 0), 0xA094: (1, 1, 0)}),
    party("PartyClient_HandleStopDemoMsg", seeds=300, keep=("?0bdSecurityID",), more=film,
          fields={0xA098: (1, 1, 1, 0), 0xA094: (1, 1, 0)}),
    # Demo_ReadHeartbeat's party is never set
    party("PartyClient_HandleDemoHeartbeatMsg", seeds=500, keep=("?0bdSecurityID",), more=film,
          fields={0xA098: (1, 1, 1, 0), 0xA094: (1, 1, 0)}, calls={"Demo_ReadHeartbeat": "v:ixq"}),
    party("PartyClient_HandleProfilesMsg", words=(NUMBERS,), fakes={"MSG_ReadData": read_data, "MSG_ReadBit":
          lambda mu: S["rnd"].randrange(2)}),
    party("PartyClient_HandleProfileAckMsg", words=(NUMBERS,), fakes={"Party_FindMemberByController": MEMBER}),
    # the ddlState_t is the caller's local
    party("PartyClient_HandlePartyPrivacyMsg", seeds=400,
          calls={"DDL_Lookup_MoveTo": "i:qsx", "Store_SetProfileInt": "b:ixiq"}),
    party("PartyHost_HasRoomFor", "Pi", dvars={0x140E631E8: ((6, 18), (6, 8), (6, 5), *INT)}),
    party("PartyHost_FindOldestZombieSlot", "P", seeds=900, more=ages),
    party("PartyHost_AddAnonymousMemberAtSlot", "Pnaq"),
    party("PartyHost_AddAnonymousMember", "Paqx", seeds=400, more=full,
          fakes={"PartyHost_HasRoomFor": lambda mu: S["rnd"].random() < 0.8,
                 "PartyHost_FindOldestZombieSlot": lambda mu: S["rnd"].choice((0xFFFFFFFF, 0, 4))}),
    # 1401DB0BE: teamBased, which was tested before, is false; 1401DB0D6: no team is allowed, and the original then divides
    # by zero
    party("PartyHost_GetMaxFreeSlots", "Pi", seeds=600, dvars={0x140E631E8: ((6, 18), (6, 8), *INT)}, more=playing,
          fields={0xA0CC: (0, 0, 0, 1), 0xA0A8: (6, 6, 2, 0x1FE, 0x155, 0x400)},
          fakes={"IsServerRunning": lambda mu: S["rnd"].random() < 0.8,
                 "PartyUI_CountTeamMembers": lambda mu: S["rnd"].choice((0, 1, 2, 5, 0x7FFFFFFF))}),
    party("PartyHost_StopDemo", "PC", dvars={0x142155D20: STRING},
          fields={0xA08C: (1, 1, 0), 0xA094: (1, 1, 0), 0xA098: (1, 1, 1, 0)}),
    # PartyHost_SendGo's controller and Party_SendNewLobbyToAddr's fifth argument are never set
    party("PartyHost_HandleHeartbeatAck", seeds=600, dvars={0x142126558: STRING, 0x142155D00: STRING},
          fields={0xA08C: (0, 1, 1), 0xA0CC: (0, 0, 1)},
          fakes={**FIND, "MSG_ReadBit": lambda mu: S["rnd"].randrange(2),
                 "MSG_ReadLong": lambda mu: S["rnd"].choice((0xFFFFFFFF, 0x3F800000, 7))},
          calls={"PartyHost_SendGo": "v:qxiss", "Party_SendNewLobbyToAddr": "v:qqiixiai"}),
    party("PartyHost_HandleIHearMsg", fakes=FIND, words=(NUMBERS,), seeds=600, more=hearing,
          dvars={0x140E63008: BOOL, 0x141F048F0: BOOL}),
    party("PartyHost_EnterStartReadyState", "PCi", seeds=600, dvars={0x142126558: STRING, 0x140E628B8: BOOL},
          fakes={**SET_VARIANT, "Party_GetVetoCount": lambda mu: S["rnd"].randrange(3)},
          calls={"Dvar_SetVariant": "v:qxi", "PartyHost_GamestateChanged": "v:q"}, more=entries),
    party("PartyClient_CountMembers", "P"),
    party("Party_CountMembersAtAddr", "Pai", seeds=600, fields={0xA098: (1, 1, 0), 0xA094: (1, 1, 0)}),
    party("Party_GetConnectivityBitsForAddress", "Pa", seeds=1500),
    # jitters of 0 divide by zero
    party("Party_SetLastSessionSearch", "P", dvars={0x140E631C8: ((6, 5), (6, 5000), (6, -3), *INT)},
          calls={"getRandomUInt@bdTrulyRandomImpl": "i:q"}, fakes={"getRandomUInt@bdTrulyRandomImpl": random_source}),
    party("PartyClient_CleanUpInviteSessions", "P", more=lambda w, rnd: w.u8(0x142269D0A, rnd.choice((0, 1, 1)))),
    party("Party_JoinAttemptFailed", "PCs", strings=(b"reason",), calls={"Com_Error": "v:iss"}),
    # 1401C7A1B: Sys_Milliseconds' first call, which can't happen in the second of its two inlined copies
    party("PartyClient_HostTimedOut", "PCs", more=timed_out, seeds=1500,
          fakes={"PartyMigrate_IsEnabled": lambda mu: S["rnd"].random() < 0.9}),
    party("PartyClient_SwitchToLobby", "Cibbss", more=lobby_menu, seeds=400, strings=(b"a.cfg", b"b.cfg", None)),
    party("PartyHost_ClearMembers", "P", seeds=5),
    party("PartyHost_RemoveAllPartyMembersAtSlotAddress", "Pnbs", seeds=600),
    party("PartyHost_MarkPacketReceivedForClients", "Pa", fakes=FIND, seeds=600, more=networks),
]
