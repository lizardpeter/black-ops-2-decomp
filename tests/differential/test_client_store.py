"""client/cl_main.cpp, splitscreen.cpp, client_mp/cl_milestone.cpp, cl_rank.cpp, demo_party.cpp and the server's
sv_game.cpp in the Store, with auto() (its docstring has the method) and the state they test made here. party() and its
lobbies are test_party_store.py's.
"""
import functools
import random
import struct

from unicorn import x86_const as X

import test_party_store as P
from auto import POOL, auto
from harness import OBJECTS

# the addresses below are Store MP's; Zombies' and Campaign's are shown to be the same code (tools/match/twins.py)
auto = functools.partial(auto, builds=["t6mp_msstore"])

UI = 0x140E61790             # clientUIActives: flags, keyCatchers, connectionState
DEMO = 0x1425A3280
PLAYBACK = 0x143100000       # 0x270000 bytes of the exe's own data that nothing here uses
CHALLENGES = 0x143C26390     # s_challengeTableInfo
ITEMS = 0x1443B2110          # s_unlockableItems
RANKS = 0x143C470B0          # s_rankData
SPLITSCREEN, NAME_DVAR, MAXCLIENTS = 0x140E5CB98, 0x140E62658, 0x141F04878
S = P.S


def reg(mu, name):
    return mu.reg_read(getattr(X, f"UC_X86_REG_{name}"))


# ---- commands ------------------------------------------------------------------------------------------------------
def client(w, rnd):
    w.write(UI, struct.pack("<3i", rnd.randrange(4), rnd.randrange(16), rnd.choice((0, 3, 4, 9, 10))))
    w.u8(0x14301F526, rnd.randrange(2))


def demo(w, rnd):
    """The demo's state and whether a clip's preview runs."""
    client(w, rnd)
    w.u32(DEMO + 0x88, rnd.choice((2, 2, 2, 1, 0)))
    w.u8(DEMO + 0xB0688, rnd.choice((1, 1, 0)))
    w.u64(DEMO + 0xB0680, PLAYBACK)
    w.u32(PLAYBACK + 0x1017A4, rnd.choice((0, 2, 4)))
    w.u32(PLAYBACK + 0xEE790, 8)
    for i in range(8):
        w.u32(PLAYBACK + 0xED4C8 + 0x60 * i + 0x20, rnd.randrange(5) - 1 & 0xFFFFFFFF)


def one(name, args="", **kw):
    return P.party(name, args, **kw)


def directory(m, mu):
    """GetCurrentDirectoryA"""
    m.program_write(reg(mu, "RDX"), b"C:\\Games\\T6\0")
    m.observed.append(("GetCurrentDirectoryA", reg(mu, "RCX") & 0xFFFFFFFF))
    mu.reg_write(X.UC_X86_REG_RAX, 11)


def path_format(mu):
    """Com_sprintf("\"%s\\%s\"")"""
    m = S["w"].m
    text = P.printed(mu, 3, m.read_cstr(reg(mu, "R8")))
    m.program_write(reg(mu, "RCX"), text + b"\0")
    return len(text)


P.IMPORTS["kernel32.dll!GetCurrentDirectoryA"] = (directory, 0)
USED = {"StoreSetControllerInUse": "v:ib"}
CLANS = (b"", b"ab", b"A^1z", b"\xbc\xbd-9", b" x y ", b"\x1fq\xc0Q")

CASES = [
    one("CL_Command_DisableAllButPrimaryClients", calls=USED, more=client),
    one("CL_Command_SetClientNotBeingUsed", calls=USED, more=client),
    one("CL_Command_SetClientBeingUsedAndPrimary", calls=USED),
    one("CL_Command_SetClientBeingUsedAndPrimaryAndActive", calls=USED, more=client),
    one("CL_Command_SetClientBeingUsedAndActive", calls=USED, more=client),
    one("CL_LocalClient_SetActive", "0b", more=client),
    # two results the callers never read, by pointers to their locals
    one("CL_OpenedIWDList_f", calls={"FS_LoadedIwds": "v:xx"}, seeds=2),
    one("CL_ReferencedIWDList_f", calls={"FS_ReferencedIwds": "v:xx"}, seeds=2),
    one("CL_Clientinfo_f", seeds=20),
    one("CL_Live_StopPrivateParty", more=lambda w, rnd: w.u64(P.PARTY_DATA + 8, rnd.choice((0, POOL)))),
    one("CL_startSingleplayer_f", calls={"Com_sprintf": "i:xisss"}, fakes={"Com_sprintf": path_format}, seeds=10),
    one("CL_startZombies_f", seeds=10),
    one("CL_startMultiplayer_f", seeds=10),
    one("CL_FlushGumps", seeds=2),
    # the tag is the caller's local
    one("CL_SanitizeClanName", "C", calls={"LiveStats_SetClanTagText": "v:is"},
        fakes={"Clan_GetName": lambda mu: S["w"].cstr(S["name"]) if S["name"] is not None else 0},
        more=lambda w, rnd: S.update(name=rnd.choice(CLANS + (None,)))),
    one("CL_Live_PartyPlay", fakes={"PartyClient_CountMembers": lambda mu: S["rnd"].choice((0, 1, 1, 2))}),
    one("CL_ResetStats_f", calls={"StoreLiveStatsReset": "v:ibi"}, seeds=5),
    one("CL_ControllerIndex_GetUsername", "C", ret="cstr", dvars={NAME_DVAR: P.STRING},
        more=lambda w, rnd: [w.u32(0x143051578 + 0x1170 * i, rnd.choice((0, 1, 2, 0xFFFFFFFF))) for i in range(2)]),
    one("Demo_IsClipPreviewRunning", more=demo),
    one("Demo_AbortFileshareDownload_f"),
    one("Demo_PartyPlayDemo_f", fakes={"PartyClient_CountMembers": lambda mu: S["rnd"].choice((0, 1, 1, 2))},
        calls={"PartyHost_StartDemo": "v:xx"}),
    one("Demo_PartyStopDemo_f", fakes={"PartyClient_CountMembers": lambda mu: S["rnd"].choice((0, 1, 1, 2))},
        calls={"PartyHost_StopDemo": "v:xx"}),
    one("Demo_Back_f", more=demo, words=(P.NUMBERS,), seeds=400,
        fakes={"Demo_GetKeyFrameForJumpBack": lambda mu: S["rnd"].choice((0xFFFFFFFF, 0, 7))}),
    one("Demo_GetTimeScaleModeNameForDollyCamMarker", "i", ret="cstr", more=demo, seeds=300),
]


# ---- challenges ----------------------------------------------------------------------------------------------------
ROW = 0x58
TABLE, CELLS = OBJECTS + 0x180000, OBJECTS + 0x181000
HASHES = (-5, 3, 3, 3, 9, 10, 10, 40)


def challenges(w, rnd):
    """Rows sorted by hash, of few types and groups, with some items excluded; the unlockable items' groups."""
    table = bytearray()
    for i in range(20):
        table += struct.pack("<QiIHHHBBBb6xQiIHbB8I4x", w.cstr(f"stat{i}") if i < 3 else 0, sorted(HASHES * 2)[min(i, 15)],
                             rnd.choice((1, 10, 10, 50, 100)), rnd.choice((i, i, i, 0)), rnd.randrange(6), 0,
                             rnd.choice((0, 5, 30)), 0, rnd.choice((0, 1, 2)) | rnd.randrange(3) << 4,
                             rnd.choice((1, 1, 1, 0, 2, 3, 4, 5)), 0, 0, 0, 0, rnd.choice((2, 2, 2, 3)), 0,
                             *(rnd.choice((0, 0xFFFFFFFF, 0xA5A5A5A5)) for _ in range(8)))
    w.write(CHALLENGES, bytes(table[:ROW * 20]))
    for t in range(5):
        w.write(CHALLENGES + 0x16000 + 40 * t, struct.pack("<20h", *(rnd.choice((0, 0, 4)) for _ in range(20))))
        w.write(CHALLENGES + 0x160C8 + 40 * t, struct.pack("<20h", *(rnd.choice((0, 1, 6, 12, 15)) for _ in range(20))))
    for i in (0, 5, 33, 255):
        w.u8(ITEMS + 8 + 0x98 * i + 0xB, rnd.choice((4, 4, 4, 0)))
        w.u32(ITEMS + 8 + 0x98 * i + 0x18, rnd.choice((2, 2, 3)))


def challenge(name, letters, seeds=600, more=challenges, **kw):
    """args: t a type, h a hash, I an item, v a stat's value, p a prestige or rank, r a row, e an entry, k a count."""
    case = auto(name, setup=lambda w, rnd: (S.update(w=w, rnd=random.Random(rnd.random())), more(w, rnd)),
                seeds=seeds, **kw)
    for i, given in enumerate(case["inputs"]):
        rnd = random.Random(f"{name} {i} arguments")
        make = {"t": lambda: rnd.choice((0, 1, 1, 2)), "h": lambda: rnd.choice(HASHES + (4, 100)),
                "I": lambda: rnd.choice((-1, 0, 5, 33, 255)), "v": lambda: rnd.choice((0, 1, 9, 10, 50, 100, -1)),
                "p": lambda: rnd.choice((0, 1, 2, 5, 30)), "r": lambda: ("q", rnd.choice((0,) + tuple(
                    CHALLENGES + ROW * k for k in range(1, 16)))), "e": lambda: rnd.choice((0, 0, 4)),
                "k": lambda: rnd.choice((0, 1, 6, 12, 15, -1)), "c": lambda: rnd.choice((-1, 0, 1, 3, 9))}
        given["args"] = [make[c]() for c in letters]
    return case


def ranks(w, rnd):
    top = rnd.choice((0, 1, 5, 54, 95))
    low = [100 * i for i in range(96)]
    w.write(RANKS, struct.pack("<96i", *low) + struct.pack("<96i", *(v + 100 for v in low)) +
            struct.pack("<96i", *range(1, 97)))
    w.u32(RANKS + 0xC00, top)
    w.u8(RANKS + 0xC04, rnd.choice((1, 1, 1, 0)))


def tables(w, rnd):
    """The string tables found by number, there already or not, and their names."""
    challenges(w, rnd)
    for i in range(10):
        w.u64(0x140904130 + 8 * i, w.cstr(f"mp/table{i}.csv"))
        w.u64(0x1421615B0 + 8 * i, rnd.choice((0, TABLE)))
    columns = rnd.choice((1, 2, 9))
    w.write(TABLE, struct.pack("<QiiQ", 0, columns, 4, CELLS))
    for i in range(4 * columns):
        w.write(CELLS + 0x10 * i, struct.pack("<Qi4x", rnd.choice((0, w.cstr(str(i)), w.cstr(str(i)))), i))
    w.u32(0x14449E74C, rnd.choice((0, 0, 0, 11)))


STATS = (b"kills", b"WINS", b"deaths", b"score")


def hashed(text):
    h = 0x1505
    for c in text.lower():
        h = (h * 33 + c) & 0xFFFFFFFF
    return h


def lookup(w, rnd):
    """gametypeChallengeHashLookup: the plain stats' hashes, the challenges' names, and each game type's hashes."""
    count, plain = rnd.randrange(4), rnd.randrange(3)
    at = CHALLENGES + 0x20CF8
    w.write(at, struct.pack("<Qi4xQQi", 0, plain, CELLS, CELLS + 0x100, count))
    w.write(CELLS, struct.pack("<3I", *(hashed(t) for t in STATS[:3])))
    w.write(CELLS + 0x100, struct.pack("<3Q", *(w.cstr(f"name{i}") for i in range(3))))
    for i in range(60):
        w.u32(CHALLENGES + 0x1E458 + 0x10 * i, hashed(rnd.choice(STATS)))


def game_type_stat(name):
    case = auto(name, setup=lookup, seeds=300, ret="cstr", imports={
        "api-ms-win-crt-string-l1-1-0.dll!tolower": (lambda m, mu: mu.reg_write(
            X.UC_X86_REG_RAX, ord(chr(reg(mu, "RCX") & 0xFF).lower())), 0)})
    for i, given in enumerate(case["inputs"]):
        rnd = random.Random(i)
        given["args"] = [rnd.choice([t + b"\0" for t in STATS] + [b"Kills\0", b"none\0", b"\0", 0]), rnd.choice((-1, 0, 1, 7))]
    return case




def load_table(mu):
    """StringTable_GetAsset: the table, or none."""
    S["w"].m.program_write(reg(mu, "RDX"), struct.pack("<Q", S["rnd"].choice((0, TABLE, TABLE))))


def with_tables(name, letters, **kw):
    case = challenge(name, letters, **kw)
    if case["inputs"]:
        again = auto(name, setup=lambda w, rnd: (S.update(w=w, rnd=random.Random(rnd.random())), tables(w, rnd)),
                     seeds=len(case["inputs"]), **{k: v for k, v in kw.items() if k != "seeds"})
        for a, b in zip(again["inputs"], case["inputs"]):
            a["args"] = b["args"]
        return again
    return case


CASES += [
    {"name": "CL_GetChallengeType", "ret": "int", "builds": ["t6mp_msstore"], "imports": {
        "vcruntime140.dll!strcmp": (lambda m, mu: mu.reg_write(X.UC_X86_REG_RAX, compare(m, mu)), 0),
        "api-ms-win-crt-string-l1-1-0.dll!strcmp": (lambda m, mu: mu.reg_write(X.UC_X86_REG_RAX, compare(m, mu)), 0)},
     "inputs": [[0]] + [[t + b"\0"] for t in (b"global", b"group", b"attachment", b"gamemode", b"weapon", b"", b"globals",
                                              b"glob", b"grou", b"groups", b"attachments")]},
    challenge("FindFirstChallengeRowBSearch", "ekh", seeds=800),
    challenge("CL_FindFirstChallengeRow", "thI", keep=("FindFirstChallengeRowBSearch",)),
    challenge("CL_FindFirstWeaponChallengeRow", "thI", keep=("FindFirstChallengeRowBSearch",), seeds=800),
    challenge("CL_GetNextCompletedChallenge", "vvpprI", seeds=1500),
    game_type_stat("CL_GetGameTypeChallengeStatNameByName"),
    with_tables("CL_GetChallengeRowData", "rc", ret="cstr", fakes={"StringTable_GetAsset": load_table}),
    with_tables("CL_GetMaxPrestige", "", fakes={"StringTable_GetAsset": load_table, "StringTable_LookupRowNumForValue":
                lambda mu: S["rnd"].choice((0xFFFFFFFF, 0, 3, 4))}),
    {**auto("CL_GetRankForXp", setup=ranks, seeds=300),
     **({"inputs": [{"args": [random.Random(i).choice((-1, 0, 99, 100, 101, 450, 5399, 5400, 9599, 9600, 20000))],
                     "setup": c["setup"]} for i, c in enumerate(auto("CL_GetRankForXp", setup=ranks, seeds=300)["inputs"])]})},
]


PARSE = OBJECTS + 0x1A0000


def exceptions(w, rnd):
    """This thread's parser, in a session or in none (the original's error), with the last token given back or not."""
    challenges(w, rnd)
    num = rnd.choice((0, 1, 1, 2))
    w.write(PARSE + 0x440 * num + 0x400, struct.pack("<iiBB6xQQQi4xQQ", 0, 5, rnd.choice((0, 0, 1)), rnd.randrange(2),
                                                     0, 0, 0, 3, w.cstr("backup"), 0))
    w.u32(PARSE + 0x4400, num)
    S["tokens"] = rnd.randrange(5)
    both = rnd.choice(((1, 0), (1, 0), (0, 1), (0, 1), (0, 0), (1, 1), (None, 1), (0, None)))
    S["lists"] = [0 if v is None else w.cstr("a b" if v else "") for v in both]


def next_token(mu):
    """Com_ParseExt: a token, and at the end no text to go on with (or, once in a while, no token)."""
    S["tokens"] -= 1
    m = S["w"].m
    m.observed.append(("from", m.read_cstr(m._ptr(reg(mu, "RCX")))))
    if S["tokens"] < 0:
        m.program_write(reg(mu, "RCX"), bytes(8))
    return PARSE if S["rnd"].random() < 0.9 else 0


BIT = lambda mu: S["rnd"].choice((0xFFFFFFFF, 0, 5, 33, 255))
CASES += [
    # 1401B7172: the parser is space delimited, which was cleared just before
    challenge("ParseChallengeExceptions", "r", seeds=800, more=exceptions, calls={"Com_ParseExt": "q:xi", "CL_GetChallengeRowData": "q:qi"},
              fakes={"CL_GetChallengeRowData": lambda mu: S["lists"][reg(mu, "RDX") & 0xFFFFFFFF == 13],
                     "Com_GetParseThreadInfo": lambda mu: PARSE, "Com_ParseExt": next_token, "Com_BeginParseSession":
                     lambda mu: None, "BG_UnlockablesGetItemIndexFromRef": BIT, "LiveStats_GetGameTypeIndexFromRef": BIT,
                     "BG_UnlockablesGetItemGroupFromName": BIT, "BG_GetAttachmentIndex": BIT}),
]


def compare(m, mu):
    a, b = m.read_cstr(reg(mu, "RCX")), m.read_cstr(reg(mu, "RDX"))
    return 0 if a == b else 1 if a > b else 0xFFFFFFFF


# ---- server --------------------------------------------------------------------------------------------------------
CLIENTS = OBJECTS + 0x190000


def server(w, rnd):
    w.u64(0x142FFE118, CLIENTS)  # svs.clients
    w.u32(CLIENTS + 0x40480, 0x1234)
    w.u32(0x142FFD588, 15)       # svs.packetBackupMask


def netchan(w, rnd):
    server(w, rnd)
    w.u32(CHANNEL, rnd.randrange(100))                 # outgoingSequence
    w.u32(CHANNEL + 0x3C, rnd.choice((0, 0, 1)))       # unsentFragments
    w.write(CLIENTS + 0x5818, b"\x5a" * 0x2A40 * 16)


CHANNEL = OBJECTS + 0x1F0000


def with_args(case, *args):
    for given in case["inputs"]:
        given["args"] = list(args)
    return case


def guid_args(case):
    for i, given in enumerate(case["inputs"]):
        given["args"][0] = random.Random(i).choice((-1, -1, 0, 0, 1, 2, 5, 18))
    return case


CASES += [
    guid_args(one("SV_GameSendServerCommand", "iis", dvars={MAXCLIENTS: P.INT}, more=server,
                  calls={"SV_SendServerCommand": "v:qiss"}, seeds=300)),
    guid_args(one("SV_GetGuid", "i", dvars={MAXCLIENTS: ((6, 1), (6, 1), *P.INT)}, more=server)),
    one("SV_HostMigrationStart_f", more=lambda w, rnd: (
        w.u8(0x144093D7C, rnd.choice((0, 0, 1))), w.u32(0x141EF9A00, 1),
        w.u32(0x141EF9A00 + 0xAC, rnd.choice((1, 2, 2, 3))), w.u64(0x141EF9A00 + 0xD0, POOL)), seeds=300),
    with_args(one("SV_Netchan_TransmitNextFragment", more=netchan, seeds=40), ("q", CLIENTS), ("q", CHANNEL)),
]


# ---- films, keys and the old host's migration ----------------------------------------------------------------------
MIGRATION = 0x144093A80


def film(w, rnd):
    """demo() and the rest of what stops a film: its end, a pause, a clip, a download that is behind."""
    demo(w, rnd)
    w.u8(DEMO + 0x200E8, rnd.choice((0, 0, 0, 1)))            # header.isDemoClip
    w.u8(DEMO + 0x2AEE8, rnd.choice((0, 0, 0, 1)))            # shutdownInProgress
    for at, values in ((0, (0, 0, 1)), (0x13, (0, 1, 1)), (0x63578, (0, 0, 0, 1)), (0xEE7F0, (0, 1))):
        w.u8(PLAYBACK + at, rnd.choice(values))
    for at, values in ((0xD4C00, (0, 1, 2, 2)), (0xD4C04, (0, 1, 2, 2)), (0x243FC0, (0, 3, 20)), (0x1017A4, (0, 0, 2, 3, 4)),
                       (0xEE864, (0, 0xEFFFF, 0xF0000)), (0xEE790, (0, 1, 8, 8))):
        w.u32(PLAYBACK + at, rnd.choice(values))
    w.u64(PLAYBACK + 0xEE868, rnd.choice((0, POOL, POOL)))    # mainClipRecordingBuf
    for i in range(8):
        w.u32(PLAYBACK + 0xED4C8 + 0x60 * i, 1000 * i + 500)
    w.u64(CGARRAY, CG)
    w.u32(CG + 0x4808C, rnd.choice((0, 500, 1200, 3500, 90000)))  # time
    w.u32(0x142656970, rnd.randrange(7))                      # the download's phase, writer and what is read
    w.u32(0x14438BBCC, 1000)
    w.u32(0x1426568E4, rnd.choice((1000, 0x10000 + 999, 0x10000 + 1000)))
    if rnd.random() < 0.05:
        w.u64(DEMO + 0xB0680, 0)


PAUSE, CGARRAY, CG = 0x1425A3268, 0x140E53A20, OBJECTS + 0x60000
SPEED = lambda mu: S["rnd"].choice((0.0, 1.0, -1.0, 0.5))


def migration(w, rnd):
    server(w, rnd)
    state = rnd.choice((2, 2, 2, 1, 3))
    w.u32(MIGRATION, state)
    for i in range(18):
        w.write(MIGRATION + 4 + 0x14 * i, struct.pack("<5i", rnd.choice((0, 1, 1, 2, 2)), 1, 2, 77, 4))
    w.u32(MIGRATION + 0x2EC, rnd.choice((0, 1, 5)))
    w.u32(0x143EC558C, rnd.choice((0, 1200, 5000, 38400, 100000)))
    w.u32(CLIENTS, rnd.choice((1, 4, 5)))  # the first client's state


def one_client(case, *choices):
    for i, given in enumerate(case["inputs"]):
        given["args"][0] = random.Random(i).choice(choices)
    return case


ONE = (None, (6, 0), (6, 1), (6, 1), (1, 1), (2, 1.5), (8, "1"), (7, 1))  # an int dvar of any type, at most 1
FILM_DVARS = {0x1425A3240: ONE}
ARGUMENTS = OBJECTS + 0x1F8000
CASES += [
    one("Demo_IsPaused", more=film, dvars={PAUSE: P.BOOL}, seeds=300),
    one("Demo_IsTimeStopped", more=film, seeds=3000, fakes={"Demo_IsPaused": lambda mu: S["rnd"].random() < 0.2}),
    # the local client is never set for Demo_GetInterpolatedTimeScaleForDollyCamMarker
    one("Demo_IsTimeScaleAdjustmentEnabled", "0", more=film, seeds=600,
        calls={"Demo_GetInterpolatedTimeScaleForDollyCamMarker": "f:xi"},
        fakes={"Demo_GetInterpolatedTimeScaleForDollyCamMarker": SPEED}),
    one("Demo_CanStartClipRecord", "0", more=film, seeds=3000),
    one("Demo_SwitchPlayer", "0bi", more=film, dvars=FILM_DVARS, seeds=1000),
    one("Key_Unbind2_f", words=((b"MOUSE1", b"nokey"),),
        calls={"Key_StringToKeynum": "i:xsx"}, fakes={"Key_StringToKeynum": lambda mu: S["rnd"].choice((0xFFFFFFFF, 0, 200))}),
    one("Key_ClearStates", "0", seeds=20, more=lambda w, rnd: [
        w.u32(0x140E5D364 + 0x10 * i, rnd.choice((0, 0, 1))) for i in range(256)]),
    # a client with no more than the first one set up: connectivity bits of 0 for it, or all of them
    one_client(one("HandleRatingMsg", "nm", more=migration, seeds=600, dvars={MAXCLIENTS: ONE},
                   fakes={"MSG_ReadLong": lambda mu: S["rnd"].choice((0xFFFFFFFF, 0, 1, 2, 0x3FFFF))}), 0, 1, 5),
    one_client(one("HandleHeaderAckMsg", "nm", more=migration, seeds=400), 0, 1, 5),
    with_args(one("SV_UpdateUserinfo_f", seeds=60, more=lambda w, rnd: (
        server(w, rnd), w.u32(0x141EF9A00, 1), w.u32(0x141EF9A00 + 0xAC, rnd.choice((1, 2, 3))),
        w.u64(0x141EF9A00 + 0xD0, ARGUMENTS), w.write(ARGUMENTS, struct.pack("<2Q", 0, rnd.choice((0, w.cstr("\\name\\x"))))))),
        ("q", CLIENTS)),
]


def ring(w, rnd):
    """The command ring's newest command, and one per slot that says which it is."""
    w.u64(CLIENTS_ACTIVE, ACTIVE)
    w.u32(ACTIVE + 0x44AC4, 1000)
    for i in range(128):
        w.write(ACTIVE + 0x42CC4 + 0x3C * i, bytes((i * 7 + j) & 0xFF for j in range(0x3C)))


def each(case, *choices):
    for i, given in enumerate(case["inputs"]):
        given["args"] = list(choices[i % len(choices)])
    return case


CLIENTS_ACTIVE, ACTIVE, COPY = 0x140E61BF8, OBJECTS + 0x100000, OBJECTS + 0x1F9000
CASES += [
    # the first argument is never read; va never gives null (1401F54FA)
    each(one("PartyUI_NameWithClan", ret="cstr", seeds=13), (0, b"\0", 0), *((0, tag, name) for tag in (b"\0", b"ab\0", b"A^1z\0")
         for name in (b"\0", b"someone\0", b"a name that is longer than the forty-two characters kept\0"))),
    each(one("CL_GetUserCmd", more=ring, seeds=10, calls={"Com_Error": "v:isii"},
             fakes={"Com_Error": P.no_return}),
         *((0, n, ("q", COPY)) for n in (1000, 999, 873, 872, 500, 1001, 1100, 0, -1))),
    # its white (14019E3D0) is for codes above '9', which are made '7' first
    each(one("CL_LookupColor", seeds=256, more=lambda w, rnd: w.write(TEAM_COLORS, struct.pack("<8f", *range(3, 11)))),
         *((c, ("q", COPY)) for c in range(256))),
    one("CL_ForceVoiceFail_f", words=(P.NUMBERS,), seeds=300),
    one("CL_LoadGump", words=((b"hud", b"", None), P.NUMBERS, P.NUMBERS), seeds=300,
        calls={"Sys_GumpPrint": "v:s"}),
    # every caller gives 1024, which the Store's code has as a constant; a client's userinfo is never at 0 (1403D2756)
    each(one("SV_GetUserinfo", dvars={MAXCLIENTS: P.INT}, seeds=60, more=lambda w, rnd: (
        server(w, rnd), w.write(CLIENTS + 0x748, rnd.choice((b"\0", b"\\name\\x\0", b"u" * 0x500))))),
        *((n, ("q", COPY), 1024) for n in (0, 0, 0, -1, 18))),
]
TEAM_COLORS = 0x143C11C00
