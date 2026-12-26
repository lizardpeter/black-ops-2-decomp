"""demo/demo_common.cpp, demo_ui.cpp, demo_contentserver.cpp, demo_playback.cpp, demo_recording.cpp and server/sv_client.cpp,
sv_migration.cpp, sv_snapshot.cpp, sv_main_mp.cpp, qcommon/files.cpp and universal/com_files.cpp in the Store, with auto()
(its docstring has the method). party() and its command line are test_party_store.py's.
"""
import random
import struct

import test_client_party_store as K
import test_client_store as C
import test_party_store as P
from auto import POOL
from harness import OBJECTS

S, reg, one = P.S, C.reg, K.one
DEMO, PLAYBACK = C.DEMO, C.PLAYBACK          # PLAYBACK: 0x270000 bytes of the exe's own data that nothing here uses
UI, CG, SVS_CLIENTS = C.UI, OBJECTS + 0x130000, 0x142FFE118
CLIENT_SIZE = 0x4E380
some = lambda *values: lambda mu: S["rnd"].choice(values)


def demo(w, rnd):
    """The demo's state, its playback and the cgame."""
    w.u32(DEMO + 0x88, rnd.choice((2, 2, 2, 1, 0)))
    w.u32(DEMO + 0x8C, rnd.choice((0, 1, 2, 3)))
    w.u8(DEMO + 0xB0688, rnd.choice((1, 1, 1, 0)))
    w.u64(DEMO + 0xB0680, PLAYBACK)
    w.write(DEMO + 0x200DC, struct.pack("<3i9B", rnd.randrange(256), 18, rnd.randrange(18), *(rnd.randrange(2) for _ in range(9))))
    w.u32(DEMO + 0x2AEF0, rnd.choice((-1, 1000, 5000)) & 0xFFFFFFFF)
    w.write(PLAYBACK, struct.pack("<?3xffi?????", False, 1.0, rnd.choice((65.0, 80.0)), 3, *(rnd.randrange(2) for _ in range(5))))
    w.u32(PLAYBACK + 0x64, rnd.randrange(9999))
    w.u64(PLAYBACK + 0x60580, rnd.choice((0, POOL, POOL)))
    w.write(PLAYBACK + 0xEBCF0, struct.pack("<6f", *(rnd.uniform(-999, 999) for _ in range(6))))
    w.u32(PLAYBACK + 0x1017A4, rnd.choice((0, 2, 4)))
    w.u8(PLAYBACK + 0x1017BA, rnd.randrange(2))
    w.u32(PLAYBACK + 0x101800, rnd.randrange(9999))
    w.u32(PLAYBACK + 0x243FC0, rnd.choice((0, 1, 5)))
    w.u64(0x140E53A20, CG if not S.get("no_cgame") or rnd.random() < 0.9 else 0)
    w.u64(CG + 0x30, rnd.choice((0, POOL, POOL)))
    for at in (0x4DC04, 0x4DC30, 0x4E778, 0x4E7A4):
        w.write(CG + at, struct.pack("<2i", 0x5A5A, 0x01010101))


def markers(w, rnd):
    demo(w, rnd)
    count = rnd.choice((0, 1, 3, 8))
    w.u32(PLAYBACK + 0xEE790, count)
    for i in range(9):
        at = PLAYBACK + 0xED4C8 + 0x60 * i
        w.u32(at, 1000 * i + rnd.randrange(900))
        w.write(at + 0x20, struct.pack("<if", rnd.choice((0, 1, 1, 2, 3)), rnd.choice((0.25, 1.0, 2.0))))
    w.ptr(0x140E53A20, CLOCK - 0x4808C)
    w.u32(CLOCK, rnd.randrange(9000))


CLOCK = OBJECTS + 0x1F0000


def tagged(w, rnd):
    demo(w, rnd)
    w.write(PLAYBACK + 0x101298, b"\x5a" * 0x7C)
    for i in range(5):
        # thirty places in the clip's list, and more than thirty players overrun it: at most 25 here
        w.write(PLAYBACK + 0x1017C0 + 0x10200 * i + 0x10184, struct.pack("<6i", rnd.randrange(6), *(
            rnd.choice((-1, 0, 1, 2, rnd.randrange(30))) for _ in range(5))))


MENUS = OBJECTS + 0x1E0000


def menus(w, rnd):
    demo(w, rnd)
    C.client(w, rnd)
    count = rnd.choice((0, 1, 3))
    w.u32(0x142123D80, count)
    for i in range(3):
        w.write(0x142123C80 + 0x10 * i, struct.pack("<QQ", MENUS + 0x100 * rnd.randrange(3), 0))
    w.u32(0x14212560C, rnd.choice((0, 3, 7, 8, 9, 10, 11)))
    w.u8(0x1443C54F8, rnd.choice((0, 0, 0, 1)))
    w.u32(UI + 4, rnd.choice((0, 8, 0, 0x10)))
    w.u64(0x142155CA0, rnd.choice((0, 0, 0, 1 << 22, 1 << 34, 1 << 26, ~(1 << 22 | 1 << 34 | 1 << 26) & (1 << 64) - 1)))
    w.write(P.CLIENTS, struct.pack("<6i", 1, rnd.choice((0, 0, 0, 2)), 0, 0, 0, 0))


MENU_FOUND = {"Menus_FindByName": lambda mu: S["rnd"].choice((0, 0, MENUS, MENUS + 0x100)),
              "Menu_IsVisible": some(0, 1)}
# the fourth argument is left over in a register, the function takes three
MENU_CALLS = {"Menu_IsVisible": "b:iqq"}


def summary(mu):
    """LiveStorage_FileShare_WriteSummary: what the caller's local holds, without its padding."""
    data = bytes(mu.mem_read(reg(mu, "RDX"), 0x48))
    fields = list(struct.unpack("<QixxxxQIxxxxQIIQQQ", data))
    for i in (8, 9):  # the callbacks: which of the four (the reconstruction's are the linker's jumps to them)
        code = bytes(mu.mem_read(fields[i], 6))
        if code[:2] == b"\xff\x25":
            fields[i], = struct.unpack("<Q", mu.mem_read(fields[i] + 6 + struct.unpack("<i", code[2:])[0], 8))
        fields[i] = CALLBACKS.get(fields[i], fields[i])
    S["w"].m.observed.append(("summary", *fields))
    return 0


CALLBACKS = {}


def summaries(w, rnd):
    demo(w, rnd)
    m = w.m
    for name, va in (("Demo_SaveScreenshotSummarySuccess", 0x1405DC6C0), ("Demo_SaveScreenshotFailure", 0x140396200),
                     ("Demo_UploadClipSummarySuccess", 0x1405DC9D0), ("Demo_UploadClipFailure", 0x1405DCC60)):
        CALLBACKS[va] = name
    w.u32(0x143064A00, rnd.randrange(60))


def message(w, rnd):
    demo(w, rnd)
    K.byte_order(w)
    size = rnd.choice((256, 256, 256, 1, 2, 3, 5, 0))
    w.write(MESSAGE, struct.pack("<iiQQiiiiiiii", 0, 0, MESSAGE + 0x40, 0, size, 0, 0, 0, 0, 0, 0, 0))
    w.write(MESSAGE + 0x40, b"\xcc" * 0x100)


MESSAGE = OBJECTS + 0x1D0000


def entity(w, rnd):
    demo(w, rnd)
    times = lambda: rnd.choice((0, 100, 5000, 5000, 9000, rnd.randrange(12000)))
    w.write(ENTITY, struct.pack("<62i", *(rnd.randrange(1 << 31) for _ in range(62))))
    for at in (0x80, 0x10, 0x34, 0x54, 0x5C):
        w.u32(ENTITY + at, times())
    for at in (0x14, 0x38):
        w.u32(ENTITY + at, rnd.choice((0, 50, 3000, 9000)))
    w.write(ENTITY + 0xD8, struct.pack("<H", rnd.choice((0, 0, 4, 4, 1))))


ENTITY = OBJECTS + 0x1C0000
CLIENTS = PLAYBACK  # svs.clients: five of them, 0x4E380 bytes each


def clients(w, rnd):
    w.ptr(SVS_CLIENTS, CLIENTS)
    far = rnd.random()
    for i in range(5):
        at = CLIENTS + CLIENT_SIZE * i
        w.u32(at, rnd.choice((0, 1, 2, 4, 5, 5, 5)))
        w.u32(at + 0x30, rnd.choice((0, 2, 4, 4, 4)))
        w.u32(at + 0x54, rnd.randrange(2))
        w.u32(at + 0x58, 0)
        w.u64(at + 0x68, POOL + 0x4000)
        w.u32(at + 0x53A4, rnd.randrange(1 << 30))
        w.u32(at + 0x2FC18, rnd.choice((0, 50, 399)) if rnd.random() > far else rnd.choice((400, 999)))
        w.u32(at + 0x4048C, rnd.choice((0, 0, 1)))
        w.write(at + 0x4C9C2, bytes(rnd.choice((0, 0xFF, 0x5A)) for _ in range(0x40)))
        w.u32(at + 0x4E248, 0)
        w.u64(at + 0x4E250, rnd.choice(((1 << 41) - 1, (1 << 41) - 1, (1 << 41) - 1, 1, (1 << 42) - 1)))
        w.u32(at + 0x4E258, rnd.randrange(2))
    K.byte_order(w)
    w.u32(0x143ED8224, rnd.choice((0, 1, 4)))
    for i in range(3):
        w.u64(0x143044BC0 + 0x70 + 0x48 * i, rnd.choice(P.XUIDS))


def players(name, args, **kw):
    """n a client number below 5, t a team, D a DDL state, V a value, c a client, M a message, B a buffer or none, z its size."""
    kw.setdefault("more", clients)
    case = one(name, "0" * len(args), **kw)
    for i, given in enumerate(case["inputs"]):
        rnd = random.Random(f"{name} {i}")
        make = {"n": lambda: rnd.randrange(5), "t": lambda: rnd.randrange(10), "D": lambda: ("q", STATE), "V": lambda: ("q", POOL),
                "c": lambda: ("q", CLIENTS + CLIENT_SIZE * rnd.randrange(5)), "M": lambda: ("q", MESSAGE),
                "B": lambda: ("q", rnd.choice((0, POOL + 0x8000))), "z": lambda: rnd.choice((0x4000, 4, 3))}
        given["args"] = [make[a]() for a in args]
    return case


STATE = OBJECTS + 0x1B0000


def stat(w, rnd):
    """A ddlState_t, its member and its ddl."""
    clients(w, rnd)
    count = rnd.choice((1, 1, 4))
    w.write(STATE, struct.pack("<iiQQi4x", rnd.choice((0, 7, 8, 100, 130, 255, 256)), 0, rnd.choice((0, STATE + 0x40, STATE + 0x40,
                               STATE + 0x40)), STATE + 0x100, 0))
    w.write(STATE + 0x40, struct.pack("<Q10i", 0, count * rnd.choice((1, 7, 8, 9, 32, 300)), 0, rnd.choice((0, 1, 8, 9, 7)), 0, 0,
                                      0, 0, count, 0, 0))
    w.write(STATE + 0x100, struct.pack("<ii", 1, rnd.choice((8, 256, 100000))))


def changed(w, rnd):
    stat(w, rnd)
    w.u64(STATE + 8, STATE + 0x40)


MAPS = (b"maps/mp/mp_raid.d3dbsp", b"mp_raid", b"MAPS/MP/a%b%.d3dBSP", b"maps/mpx/mp_dig", b"", b"zm_transit", b"%%", b"maps/mp",
        b"1234bsp", b"abc", b"x/y/z.bsp")
ADDON = (b"so_mp_raid", b"zo_zm_town", b"so_abc_mp_dig", b"SO_raid", b"mp_so_raid", b"so_", b"zo_x_", b"zo_ZM", b"so_m_p", b"", b"zo_mp_")


def addon_maps(w, rnd):
    """g_addonMapDefs, as the exe has it."""
    w.write(0x140A6C0A0, struct.pack("<QIIQII", w.cstr("so_"), 3, 1, w.cstr("zo_"), 3, 1))


def base_name(mu):
    """Com_IsAddonMap: the name it's given, or another."""
    if S["rnd"].random() < 0.5:
        S["w"].m.program_write(reg(mu, "RDX"), struct.pack("<Q", S["w"].cstr("mp_other")))
        return 1
    return 0


def opened(mu):
    """FS_FOpenFileReadForThread: a file and its length, or none."""
    file, length = S["rnd"].choice(((3, 100), (3, 0), (0, 0xFFFFFFFF), (0, 5), (4, 0xFFFFFFFF)))
    S["w"].m.program_write(reg(mu, "RDX"), struct.pack("<Q", file))
    return length


def path(mu):
    """Com_sprintf"""
    m = S["w"].m
    text = P.printed(mu, 3, m.read_cstr(reg(mu, "R8")))
    m.program_write(reg(mu, "RCX"), text + b"\0")
    return len(text)


def client_message(mu):
    """SendToClient: the packet, which is the caller's local."""
    m = S["w"].m
    m.observed.append(("packet", bytes(mu.mem_read(reg(mu, "RDX"), reg(mu, "R8") & 0xFFFF))))
    return 1


def embedded(mu):
    """MSG_Embed: the message that goes into the other, which is the caller's local."""
    m, at = S["w"].m, reg(mu, "RDX")
    m.observed.append(("message", bytes(mu.mem_read(at, 0x34))))


OPTIONS = (None, (1, 0), (1, 1), (1, 1), (8, "0"), (8, "1"))
CASES = [
    one("Demo_IsEnabled", dvars={0x142656718: OPTIONS, 0x142656728: OPTIONS}, seeds=400, fakes={
        "G_ExitAfterConnectPaths": some(0, 0, 0, 1)}, more=lambda w, rnd: w.u32(0x143ED8224, rnd.choice((0, 2, 2, 1)))),
    one("Demo_PreviewSegment_f", more=demo, words=(P.NUMBERS,), seeds=400),
    one("Demo_FreeCameraCalcView", "0", more=demo),
    one("Demo_IsSaveMenuOpen", "l", more=menus, fakes=MENU_FOUND),
    one("Demo_IsDollyCamMenuOpen", "l", more=menus, fakes=MENU_FOUND),
    one("Demo_IsErrorDialogOpen", "l", more=menus, fakes=MENU_FOUND),
    one("Demo_IsPauseMenuOpen", "l", more=menus, fakes=MENU_FOUND, calls=MENU_CALLS, seeds=400),
    one("Demo_ShouldDrawDemoControlsHUD", "0", more=menus, seeds=800, fakes={k: some(0, 0, 0, 0, 1) for k in (
        "Demo_IsSaveMenuOpen", "Demo_IsDollyCamMenuOpen", "Demo_IsErrorDialogOpen", "Demo_IsPauseMenuOpen")}),
    one("Demo_SaveScreenshotSuccessful", "Cx", more=summaries, fakes={"LiveStorage_FileShare_WriteSummary": summary},
        calls={"LiveStorage_FileShare_WriteSummary": "q:ix", "dwRecordEventFormat": "v:iisqi"}),
    one("Demo_UploadClipSuccess", "Cx", more=summaries, fakes={"LiveStorage_FileShare_WriteSummary": summary},
        dvars={0x1426568A0: OPTIONS}, calls={"LiveStorage_FileShare_WriteSummary": "q:ix", "dwRecordEventFormat": "v:iisqii"}),
    one("Demo_SetupForPlayerSwitch", "0", more=demo),
    one("Demo_GetInterpolatedTimeScaleForDollyCamMarker", "0n", more=markers, seeds=600),
    one("Demo_PopulateClipPlayerTags", more=tagged),
    one("Demo_ShouldGenerateKeyFrameSnapshot", "0T", more=lambda w, rnd: (S.update(no_cgame=True), demo(w, rnd),
        S.update(no_cgame=False)), dvars={0x142656548: P.INT}, seeds=800, fakes={
        "Demo_IsEnabled": some(1, 1, 1, 0)}),
    # the two messages it makes are the caller's local and a member of the playback
    one("Demo_GenerateKeyFrameSnapshot", "0m", more=lambda w, rnd: (demo(w, rnd), w.u32(0x143FCE19C, rnd.randrange(2))),
        fakes={"MSG_Embed": embedded}, calls={"MSG_Embed": "v:qx", "Demo_WriteClipCommandsInternal": "v:ixb",
                                              "Demo_GenerateUncompressedSnapshot": "v:ixqb"}),
    one("Demo_AdjustTimeForEntityState", "TTE", more=entity, seeds=1500),
    one("Demo_WriteHeader", "Mb", more=message, seeds=100),
    players("SV_SetAssignedTeam", "nt", seeds=400),
    players("SV_CacheClientStatChange", "nD", more=changed, seeds=400),
    players("SV_DoISuckAsHost", "", dvars={0x141F04878: (None, (6, 5), (6, 5), (6, 5), (6, 3), (6, 0), (1, 1), (2, 5.0), (8, "4"), (7, 5))},
            seeds=600),
    # 1403CA17A: the stats are a member of the client, never null
    players("SV_GetClientStat", "nDV", more=stat, seeds=600, fakes={"DDL_AssociateBuffer": some(0, 1, 1)}),
    # 1403D194B: an empty path, which the format never makes
    one("SV_MapExists", "s", strings=MAPS, fakes={"Com_sprintf": path, "Com_IsAddonMap": base_name, "FS_FOpenFileReadForThread": opened,
        "FS_GetMapBaseName": lambda mu: S["w"].cstr("mp_raid"), "FS_GetCurrentThread": some(0, 4, 6)},
        calls={"Com_sprintf": "i:xiss", "Com_IsAddonMap": "b:sx", "FS_FOpenFileReadForThread": "i:sxi"}),
    players("SendHeader", "n", more=lambda w, rnd: (clients(w, rnd), w.write(0x143EC5100, bytes(rnd.randrange(256) for _ in range(64)) * 18),
            w.u32(0x143FCE19C, rnd.randrange(2))), fakes={"MSG_WriteString": K.written, "SendToClient": client_message},
            calls={"MSG_WriteString": "v:xs", "SendToClient": "b:ixi"}, seeds=40),
    players("SV_BeginClientSnapshot", "cMBz", more=lambda w, rnd: (message(w, rnd), clients(w, rnd), w.u32(0x143FCE19C, rnd.randrange(2))),
            seeds=400),
    # 1403ABAB6: a name's end that is null; a name shorter than seven letters that ends in "bsp" is copied with a negative length (B0440)
    one("FS_GetMapBaseName", "s", ret="cstr", strings=MAPS, keep=("I_strnicmp", "I_stricmp")),
    one("Com_IsAddonMap", "sN", strings=ADDON, keep=("I_strnicmp",), seeds=300, more=addon_maps),
]
