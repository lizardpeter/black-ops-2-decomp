"""client/cl_migration.cpp, con_channels.cpp, cl_keys.cpp, cl_console.cpp, cl_gamepad.cpp, cl_main.cpp, cl_parse.cpp and
client_mp/cl_voice.cpp, cl_main_mp.cpp, cl_input_mp.cpp, cl_parse_mp.cpp, cl_milestone.cpp and party.cpp in the Store,
with auto() (its docstring has the method). party() and its lobbies are test_party_store.py's, challenge() is
test_client_store.py's.
"""
import random
import struct

import store_globals
import symbols
import test_client_store as C
import test_party_store as P
from auto import POOL
from harness import OBJECTS, TLS_BLOCK

UI = 0x140E61790             # clientUIActives: flags, keyCatchers, connectionState, ?, migrationState
CONNECTION = C.PLAYBACK + 0x120000
MSG_BUFFER = C.PLAYBACK + 0x150000
CHANNELS = 0x143C483E0       # pcGlob
FILTERS = CHANNELS + 0x2100
KEYS = 0x140E5D240           # playerKeys
KEYNAMES = 0x140E60790
ZONES = 0x143D4F220
S, BUILD = P.S, store_globals.store_build()
reg = C.reg


def one(name, args="", **kw):
    return P.party(name, args, **kw)


# ---- migration -----------------------------------------------------------------------------------------------------
def written(mu):
    """MSG_WriteString: the text goes into the message, as the original's does for a short plain one."""
    m, msg = S["w"].m, reg(mu, "RCX")
    text = m.read_cstr(reg(mu, "RDX")) + b"\0"
    data, = struct.unpack("<Q", mu.mem_read(msg + 8, 8))
    maxsize, cursize = struct.unpack("<ii", mu.mem_read(msg + 0x18, 8))
    if cursize + len(text) > maxsize:
        m.program_write(msg, struct.pack("<i", 1))
        return
    m.program_write(data + cursize, text)
    m.program_write(msg + 0x1C, struct.pack("<i", cursize + len(text)))


def sent(mu):
    """NET_OutOfBandData: the packet."""
    m, length = S["w"].m, reg(mu, "R9") & 0xFFFFFFFF
    m.observed.append(("packet", bytes(mu.mem_read(reg(mu, "R8"), length)) if length < 0x1000 else length))
    return 1


def byte_order(w):
    """The functions the game's start chose for numbers from a message."""
    for var, fn in ((0x1441C4FA8, "ShortNoSwap"), (0x1441C4FA0, "LongNoSwap"), (0x1441B2F38, "Long64NoSwap")):
        w.u64(var, symbols.resolve(BUILD, fn)[0])


def to_host(mu):
    """SendToHost: the data, which is the caller's local."""
    m, data = S["w"].m, reg(mu, "R8")
    m.observed.append(("data", bytes(mu.mem_read(data, reg(mu, "R9") & 0xFFFF)) if data else None))


def migration(w, rnd):
    C.client(w, rnd)
    byte_order(w)
    w.u32(UI + 0x10, rnd.choice((1, 1, 1, 1, 0, 2)))
    w.u64(0x143FF27A8, MSG_BUFFER)
    w.u32(0x143FF27B0, rnd.choice((0, 0x4B0 * 3, 0x4B0 * 3, 0x4B0 * 3 - 7)))
    w.ptr(0x140E5CB18, CONNECTION)
    w.write(CONNECTION, struct.pack("<4i", rnd.randrange(1 << 16), 0, 0, 0) + P.address(rnd))
    w.u32(CONNECTION + 0x24558, rnd.randrange(5))
    for at in (P.LOBBY_DATA, P.PARTY_DATA):
        w.u32(at + 0xA094, rnd.randrange(2))
    for at in (0x143044BC0, P.SESSIONS, P.SESSIONS + 0x2000):
        w.u8(at + 0x10, rnd.choice((0, 1, 1, 1)))
        for i in range(19):
            w.u8(at + 0x68 + 0x48 * i, rnd.choice((0, 1, 1)))
            w.u64(at + 0x70 + 0x48 * i, rnd.choice(P.XUIDS))
    w.u64(0x1430526B8, rnd.choice(P.XUIDS))
    w.u64(0x1430526B8 + 0x1170, rnd.choice(P.XUIDS))
    for i in range(18):
        w.u32(0x143C262B4 + 12 * i, rnd.choice((0, 50, 101)))


PACKET = {"MSG_WriteString": written, "NET_OutOfBandData": sent}


def block(mu):
    """MSG_ReadShort: a block's number, then its size."""
    S["reads"] = S.get("reads", 0) + 1
    return S["rnd"].choice((0, 1, 1, 2, -1, 3) if S["reads"] % 2 else (1200, 1200, 7, 0, 1201, 1)) & 0xFFFFFFFF


def fresh(w, rnd):
    migration(w, rnd)
    S["reads"] = 0


# ---- the console's channels ----------------------------------------------------------------------------------------
NAMES = (b"gamenotify", b"obituary", b"boldgame", b"subtitle", b"objnotify", b"A name that is thirty-one long.")


def channels(w, rnd):
    count = rnd.choice((0, 3, 6, 40, 255, 256))
    data = bytearray(0x2100)
    for i in range(count):
        if i and rnd.random() < 0.05:
            if i == 5:
                data[0x21 * i:0x21 * i + 0x20] = b"z" * 0x20  # a name that has no end
            continue
        name = rnd.choice(NAMES) if i < 8 else b"channel%d" % i
        data[0x21 * i:0x21 * i + len(name)] = name
    w.write(CHANNELS, bytes(data))
    w.write(FILTERS, bytes(rnd.choice((0, 0xFF, 0x5A)) for _ in range(0xE0)))


def wild(mu):
    """I_stricmpwild, for names and a lone '*'."""
    m = S["w"].m
    a, b = m.read_cstr(reg(mu, "RCX")), m.read_cstr(reg(mu, "RDX"))
    return 0 if a == b"*" or a.lower() == b.lower() else 1


def put(mu):
    """sprintf"""
    m = S["w"].m
    text = P.printed(mu, 2, m.read_cstr(reg(mu, "RDX")))
    m.program_write(reg(mu, "RCX"), text + b"\0")
    return len(text)


LISTS = (b"", b"gamenotify obituary", b"boldgame,subtitle", b" objnotify , BOLDGAME ", b"none", b"* x",
         b"x" * 255, b"channel9 channel39 gamenotify")


# ---- keys ----------------------------------------------------------------------------------------------------------
def keynames(w, rnd):
    text = [w.cstr(t) for t in ("TAB", "ENTER", "0x9", "0x1234", "UPARROW")]
    for i in range(256):
        w.u64(KEYNAMES + 8 * i, 0)
    for i, at in zip((9, 13, 40, 41, 255), text):
        w.u64(KEYNAMES + 8 * i, at)


def chat(w, rnd):
    C.client(w, rnd)
    w.write(KEYS, struct.pack("<4if i", *(rnd.randrange(9) for _ in range(6))))
    w.write(KEYS + 0x18, rnd.choice((b"hello \"all\"", b"", b"x" * 255)).ljust(0x100, b"\0"))
    w.u32(KEYS + 0x118, rnd.randrange(2))
    w.write(0x141EF91E0, struct.pack("<6i", 1, rnd.choice((0, 0, 2)), 0, rnd.choice((0, 0, 1)), 0, 0))


def key(name, **kw):
    case = one(name, "0i", **kw)
    for i, given in enumerate(case["inputs"]):
        given["args"][1] = random.Random(f"{name} {i}").choice((27, 13, 13, 13, 0xBF, 0xBF, 65))
    return case


def said(mu):
    """Com_sprintf"""
    m = S["w"].m
    text = P.printed(mu, 3, m.read_cstr(reg(mu, "R8")))[:reg(mu, "RDX") - 1]
    m.program_write(reg(mu, "RCX"), text + b"\0")
    return len(text)


# ---- the client's state --------------------------------------------------------------------------------------------
def pad(w, rnd):
    axes = [rnd.choice((0, 0x8000, 0x10000, -0x10000, 0x18000, -0x20000, rnd.randrange(-65536, 65536))) for _ in range(6)]
    maps = [v for _ in range(6) for v in (rnd.choice((-1, 0, 1, 2, 3, 4, 5)), rnd.choice((0, 1, 1)))]
    w.write(0x143C26260, struct.pack("<18i", *axes, *maps))


CL, CG, ENTITIES = (C.PLAYBACK + o for o in (0, 0x90000, 0x110000))


def client_state(w, rnd):
    C.client(w, rnd)
    w.ptr(0x140E61BF8, CL)
    w.ptr(0x140E53A20, CG)
    w.u32(0x140E5CA9C, 1)
    w.write(CL + 0x2AB0, struct.pack("<120i", *(rnd.randrange(1 << 31) for _ in range(120))))
    for at in (0x2C18, 0x2CA4):
        w.write(CL + at, struct.pack("<3f", *(rnd.uniform(-720, 720) for _ in range(3))))
    w.write(0x141EF91E0, struct.pack("<6i", 1, 0, 0, 0, 0, rnd.choice((0, 1, 0x12345))))
    w.u32(UI, rnd.choice((0, 0x20, 0x22, 0x21, 0x20)))
    w.u32(UI + 4, rnd.choice((0, 0, 8, 9, 1)))
    w.u32(UI + 8, rnd.choice((10, 10, 9)))
    w.u32(0x14212560C, rnd.choice((0, 3, 3, 4)))
    w.u32(C.DEMO + 0x88, rnd.choice((0, 0, 2)))
    w.u32(CG + 0x4808C, rnd.randrange(1 << 20))
    w.u32(CG + 0x6A638, rnd.choice((0, 0, 0x1000, 0xFFF)))


def snapshots(w, rnd):
    """A clientActive_t's ring of parsed entities, a snapshot (POOL's first, flags at 4) and an old entity."""
    client_state(w, rnd)
    count = rnd.choice((1, 5, 8))
    w.u64(CL + 0x10, ENTITIES)
    w.u32(CL + 0x18, count)
    w.u32(CL + 0x2BD8, rnd.randrange(20))
    w.write(ENTITIES, bytes(rnd.randrange(256) for _ in range(0xF8)) * 9)
    w.write(ENTITIES + 0x1000, bytes(rnd.randrange(256) for _ in range(0xF8)))
    w.u32(ENTITIES + 0x2000 + 4, rnd.choice((0, 0x10, 0x30, 0x20)))
    w.u32(ENTITIES + 0x2000 + 0x2A28, rnd.randrange(9))
    w.u32(0x142CC3490, rnd.randrange(5))
    w.write(0x142CC3494, bytes(rnd.randrange(256) for _ in range(0xF8)) * 5)


def entities(name, args, **kw):
    case = one(name, "0" * len(args), more=snapshots, **kw)
    rnd = random.Random(name)
    for given in case["inputs"]:
        given["args"] = [("q", {"cl": CL, "frame": ENTITIES + 0x2000, "old": ENTITIES + 0x1000, "msg": POOL + 0x100}[a])
                         if a else rnd.randrange(1024) for a in args]
    return case


def config_strings(w, rnd):
    w.u32(0x142D16C3C, rnd.choice((0, 7, 0xFFF0, 0xFFFB, 0xFFFA)))
    w.u32(0x141F04864, rnd.randrange(1 << 20))


def no_voice(w, rnd):
    w.u32(0x140E62648, rnd.choice((0, 3, 9, 10)))
    w.u32(0x140E6264C, rnd.choice((5000, 4800, 4801, 4807, 4808, 9000)))


def hearing(w, rnd):
    """Users at the same machine and at 127.0.0.1, in either byte order."""
    P.networks(w, rnd)
    w.write(P.CLIENTS, struct.pack("<2i", 0, rnd.choice((0, 0, 2))))
    for k, at in enumerate((P.LOBBY_DATA, P.PARTY_DATA, P.OTHER)):
        w.u32(at + 0xA094, rnd.choice((0, 1, 1)))
        for i in range(19):
            user = P.SESSIONS + 0x2000 * k + 0x68 + 0x48 * i
            w.u8(user, rnd.choice((0, 1, 1)))
            w.write(user + 0x14, P.address(rnd))
            if rnd.random() < 0.3:
                w.u32(user + 0x14, rnd.choice((0x7F000001, 0x0100007F, 0x0200007F, 0x7F, 0x01017F, 0x0101007F)))


def session(name, letters, **kw):
    """one(), with S a session: mostly one of the parties' (the party's own session or its presence one)."""
    case = one(name, letters.replace("S", "0"), **kw)
    for i, given in enumerate(case["inputs"]):
        given["args"][letters.index("S")] = ("q", P.SESSIONS + random.Random(f"{name} {i}").choice(
            (0, 0, 0x2000, 0x2000, 0x3000, 0x4000)))
    return case


def zones(w, rnd):
    data = bytearray(65 * 0x4C)
    for i in range(65):
        struct.pack_into("<3i", data, i * 0x4C + 0x40, rnd.choice((1, 4)), 0, rnd.randrange(5))
    where = rnd.choice((None, 0, 1, 30, 64))
    if where is not None:
        struct.pack_into("<3i", data, where * 0x4C + 0x40, 0x2000000, 0, rnd.choice((2, 3, 1, 4)))
    w.write(ZONES, bytes(data))
    w.u32(0x1424A3584, rnd.choice((0, 1, 1)))


def slots(w, rnd):
    for at in (0x143044BC0, 0x143043C50, 0x143044410):
        w.write(at + 0x58, struct.pack("<3i", rnd.choice((0, 0, 2)), rnd.choice((8, 12)), rnd.choice((0, 0x400, 0xBFF))))


def game_types(w, rnd):
    names = [b"tdm", b"dom", b"sd", b"mp_raid", b""]
    w.u32(0x142126AEC, rnd.choice((0, 1, 5)))
    for i in range(5):
        w.write(0x142126AF0 + 0x70 * i, rnd.choice(names).ljust(12, b"\0") + b"MPUI_%d\0" % i)


TASKS = OBJECTS + 0x190000


def tasks(w, rnd):
    w.u32(0x143ED9A14, rnd.choice((0, 4, 4, 4)))
    count = rnd.randrange(4)
    w.ptr(0x14300D550, TASKS if count else 0)
    for i in range(count):
        w.write(TASKS + 0x100 * i, struct.pack("<QQii", TASKS + 0x100 * (i + 1) if i + 1 < count else 0,
                                               rnd.choice((0x140913790, 0x140913790, 0x1409137C0)),
                                               rnd.choice((0, 1, 2, 3, 4, 5, 6)), rnd.randrange(2)))
        w.u8(TASKS + 0x100 * i + 0x51, rnd.choice((0, 0, 1)))
    S["left"] = rnd.randrange(4)


def left(mu):
    """A few times yes, then no."""
    S["left"] -= 1
    return S["left"] >= 0


FIND_PLATFORM = "?Party_FindMember@@YA?AW4ClientNum_t@@PEAUPartyData_s@@UplatformNetAdr@@@Z"


def common_address(mu):
    """dwNetadrToCommonAddr: an address made of the one it gets."""
    ip = struct.unpack("<I", mu.mem_read(reg(mu, "RCX"), 4))[0]
    S["w"].m.program_write(reg(mu, "RDX"), struct.pack("<I", ip ^ 0x5A5A5A5A) * 9 + b"\1")
    return 1


def member_at(mu):
    """Party_FindMember(party, platformNetAdr): the address it gets; the DemonWare part is only set for an internet one."""
    at = reg(mu, "RDX")
    kind, = struct.unpack("<i", mu.mem_read(at + 8, 4))
    data = bytes(mu.mem_read(at, 0x3C if kind == 4 else 0x14))
    S["w"].m.observed.append(("address", data[:6] + data[8:0x12] + data[0x14:0x39]))
    return S["rnd"].choice((0, 5, 0xFFFFFFFF))


def notify(w, rnd):
    """The console with its windows, their lines all there."""
    C.client(w, rnd)
    w.write(UI, struct.pack("<I", rnd.choice((0, 2, 3))))
    w.u32(0x140E5CA9C, rnd.choice((0, 1)))
    w.ptr(0x140E61BF8, CL)
    w.u32(CL + 0x2ABC, rnd.randrange(100000))


def rows(w, rnd):
    C.challenges(w, rnd)
    w.u32(0x143C3D520, rnd.choice((0, 5, 20, 20)))
    for i in range(20):
        w.u8(C.CHALLENGES + C.ROW * i + 0x17, rnd.choice((0, 4, 4)))


def thread(m, mu):
    """GetCurrentThreadId: the main thread, or another."""
    mu.reg_write(C.X.UC_X86_REG_RAX, S["thread"])


P.IMPORTS["kernel32.dll!GetCurrentThreadId"] = (thread, 0)


def buffers(w, rnd):
    migration(w, rnd)
    S["thread"] = rnd.choice((7, 7, 8, 8, 0))
    w.u32(0x14406FBF0, 7)
    w.write(TLS_BLOCK + 0x3C, struct.pack("<i", rnd.choice((0, S["thread"]))))
    w.u32(0x1441B24F8, rnd.choice((0, 0x1000)))
    w.u32(0x140A63A58, rnd.choice((0x80000, 0x7F000)))


CASES = [
    one("SendToHost", "xsPi", more=buffers, strings=(b"mhack", b"mdack"), fakes=PACKET, calls=dict(MSG_WriteString="v:xs")),
    one("HandlePingAckMsg", "Cam", more=migration, seeds=400, fakes={
        "MSG_ReadLong": lambda mu: S["rnd"].choice((0, 1, 5, 17, 18, 0xFFFFFFFF, 4000))}),
    # SendToHost's local client is never set where the compiler knew it isn't read
    one("HandleHeaderMsg", "Cam", more=migration, seeds=8, fakes={"SendToHost": to_host}, calls={"SendToHost": "v:xsxi"}),
    one("HandleSaveDataMsg", "Cam", more=fresh, seeds=600, fakes={
        "MSG_ReadShort": block, "MSG_ReadLong": lambda mu: S["rnd"].choice((7, 7, 8)),
        "LUI_ChecksumContinue": lambda mu: 7, "SendToHost": to_host}, calls={"SendToHost": "v:xsxi"}),
    one("HandlePingMsg", "Cam", more=migration, seeds=600, calls=dict(MSG_WriteString="v:xs"), fakes={**PACKET,
        "MSG_ReadLong": lambda mu: S["rnd"].choice((0, 5, 77777, 0xFFFFFFFF))}),
    # 1401C3A9B: a search that ended stops the loop too
    one("Con_OpenChannel", "sb", more=channels, seeds=400, strings=NAMES + (None, b"Z" * 40, b"new", b"OBITUARY", b"a name of more than thirty-one letters")),
    one("Con_InitChannelsForDestFromList", "is", more=channels, strings=LISTS + (b"y" * 256,), fakes={"I_stricmpwild": wild}),
    one("Con_InitGameMsgChannels", more=lambda w, rnd: w.u8(0x14449E750, rnd.choice((0, 0, 1))), seeds=60,
        fakes={"sprintf": put}, calls={"sprintf": "i:qsi", "_Dvar_RegisterString": "q:ssi"}),
    one("Key_StringToKeynum", "0sb", more=keynames, keep=("I_stricmp",), seeds=400, strings=(
        b"a", b"~", b"\xE9", b"", None, b"tab", b"Enter", b"0x4f", b"0xa0", b"0xZ9", b"0x9G", b"0xgg", b"0xf:", b"0x1234", b"0x9",
        b"uparrow", b"nothing", b"01ff", b"0x/`")),
    key("Message_Key", more=chat, seeds=300, fakes={"Com_sprintf": said}, calls={"Com_sprintf": "i:xisx"}),
    one("CL_GamepadAxisValue", "0i", more=pad, seeds=800),
    one("CL_FinishMove", "0m", more=client_state),
    one("CL_ShouldAllowInGameMenu", "0", more=client_state, dvars={0x140E62678: P.BOOL}),
    one("CL_ToggleMenu", "0", more=client_state, seeds=400),
    entities("CL_CopyOldEntity", ("cl", "frame", "old")),
    entities("CL_DeltaEntity", ("cl", "msg", 0, "frame", 0, "old"), fakes={
        "MSG_ReadDeltaEntity": lambda mu: S["rnd"].choice((0, 0, 1))}),
    one("StoreConfigString", "is", more=config_strings, strings=(b"", b"mp_raid", b"x" * 300)),
    one("?Party_FindMember@@YA?AW4ClientNum_t@@PEAUPartyData_s@@Unetadr_t@@@Z", "Pa", ret="int",
        fakes={FIND_PLATFORM: member_at, "dwNetadrToCommonAddr": common_address},
        calls={"dwNetadrToCommonAddr": "b:axxq", "Party_FindMember": "i:qx"}),
    # the second search finds nobody: see the source
    one("?Party_FindMember@@YA?AW4ClientNum_t@@PEAUPartyData_s@@UplatformNetAdr@@@Z", "Pa", ret="int", seeds=600),
    # 1401C2919: Sys_Milliseconds' first call can't happen in its second inlined copy
    one("CL_VoiceTransmit", "0", more=no_voice),
    session("Session_GetLocalhostUsers", "S", more=hearing),
    session("Session_GetUsersAtAddress", "Sa", more=hearing, seeds=400),
    # 1401C043B: the host's place is looked up twice, and the second time the session is one of ours as the first
    session("Party_SetVoiceConnectivityBits", "0Sb", more=hearing, seeds=800, fields={0x9FA8: (0, 1, 5, 17, 18)}),
    one("Party_SetGameTypeName", "s", more=game_types, strings=(b"tdm", b"DOM", b"sd", b"")),
    one("PartyMigrate_IsEnabled", "P", dvars={0x140E63110: P.BOOL, 0x140E63258: P.BOOL}, fields={0xA0CC: (0, 0, 1)}, seeds=600),
    one("Party_ReAddAllPlayers", "P", more=tasks, seeds=500, fakes={"Session_ModifyInProgress": left,
        "TaskManager2_TaskIsPending": lambda mu: S["rnd"].choice((0, 0, 1)),
        "TaskManager2_TaskGetInProgress": lambda mu: TASKS}),
    one("CL_Snd_Restart_f", more=zones, dvars={0x141F048F0: P.BOOL, 0x1424A3358: P.INT}, seeds=400),
    # PartyHost_DropPlayersToMatchSlots' third argument isn't read and never set here
    one("CL_Live_SessionUpdate", more=slots, dvars={0x142126558: P.STRING, 0x142155D00: P.STRING}, seeds=400,
        fakes={"CL_GetUserMaxPlayerSetting": lambda mu: S["rnd"].choice((8, 12))},
        calls={"PartyHost_DropPlayersToMatchSlots": "v:qix"}),
    one("CL_AnimateUI_f", words=((b"menu", b""), (b"item",), (b"state",), P.NUMBERS, (b"0", b"1", b"-1"))),
    C.challenge("CL_FindChallegeRowForWeaponOption", "Ie", more=rows, fakes={
        "BG_UnlockablesGetItemGroupEnum": lambda mu: S["rnd"].choice((2, 2, 3, 0xFFFFFFFF))}, seeds=800),
]
