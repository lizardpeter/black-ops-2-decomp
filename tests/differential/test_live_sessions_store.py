"""live/live_sessions_dw.cpp, live_fileshare_search.cpp and live_storage_pub.cpp, Store MP: answers of the online service."""
import struct

from unicorn import x86_const as X

from harness import OBJECTS
from test_bg_unlockables import S, put, reg
from test_live_stats_store import RCX, RDX, also, stat
from test_live_storage_store import PAYLOAD, SESSION, TASK, TASK_ARG, users

LOBBY, PARTY, MATCH, MODES, SEARCH, STATS = 0x142D72DE0, 0x142D66F70, 0x1425A3040, 0x143ED9A14, 0x14302C940, 0x14302C6C0
SESSIONS, INFO = OBJECTS + 0x9000, OBJECTS + 0xA000
NONE = {"stats": False}
some = lambda *values: lambda mu: S["rnd"].choice(values)


def sessions(w, rnd):
    users(w, rnd)
    w.write(TASK, bytes(0x60))
    w.u64(TASK + 0x48, PAYLOAD)
    w.write(PAYLOAD, struct.pack("<HxxxxxxQ", 0x101, SESSIONS))
    w.write(SESSIONS, b"\x55" * 0x80)
    w.u32(MODES, rnd.choice((0, 1, 2, 3, 4, 4, 6, 0x10)))
    w.u64(MATCH, INFO)
    w.u32(INFO + 0x17C, 1)


def modified(w, rnd):
    sessions(w, rnd)
    w.u64(TASK + 0x48, rnd.choice((SESSIONS, SESSIONS + 0x100, SESSIONS + 0x200, SESSIONS + 0x300)))
    w.u64(LOBBY, SESSIONS)
    w.write(PARTY, struct.pack("<QQ", SESSIONS + 0x100, SESSIONS + 0x200))
    w.write(LOBBY + 0xA08C, struct.pack("<iiii", rnd.choice((0, 1, 1)), 0, rnd.choice((0, 1, 1)), rnd.choice((0, 1, 1, 2))))


def search(w, rnd):
    category = rnd.randrange(12)
    w.write(SEARCH, bytes([rnd.random() < 0.3]))
    w.u32(SEARCH + 0xC, category)
    w.u32(SEARCH + 0x5C4, rnd.choice((0, 0, 0, 0xFFFFFFFF)))
    w.u32(SEARCH + 0x758, rnd.choice((0, 1, 4, 10)))
    for i in range(10):
        w.u64(SEARCH + 0x5C8 + 0x10 * i + 8, i % 7 | 1 << 40)
    for i in range(20):
        w.write(STATS + 0x20 * i, struct.pack("<QIiQQ", 0, 0xEE6CAEA0 + rnd.choice((category, category, 1)), rnd.choice((0, 0, 5)), rnd.randrange(9) | 1 << 40, INFO + 0x40 * i))
        w.u64(INFO + 0x40 * i + 0x20, rnd.getrandbits(64))


def flags(w, rnd):
    w.write(0x141EF8674, bytes([rnd.random() < 0.3]))
    w.u32(0x143ED8224, 0x55)
    for a in (0x144295D8B, 0x14304DD78, 0x14301DCB0):
        w.write(a, b"\1")


CASES = [
    stat("Session_CreateNonMatchmakingSessionSuccess", **NONE, more=sessions, seeds=200, calls={**SESSION["calls"], "bdSecurityInfo_toString": "v:qxi"},
         fakes={**SESSION["fakes"], "LiveStorage_StatsReadyToWrite": some(0, 1, 1), "IsServerRunning": some(0, 0, 1)}, inputs=TASK_ARG),
    stat("Session_ModifySessionSuccess", **NONE, more=modified, seeds=300, inputs=TASK_ARG,
         calls={"PartyHost_GamestateChanged": "v:q"}),
    stat("Live_FileshareSearch_ReadViewsSuccess", **NONE, more=search, seeds=200, inputs=TASK_ARG),
    stat("LiveStorage_RefetchOnlineWAD", **NONE, more=flags, seeds=20, fakes={"Com_Error": lambda mu: None, "Win_GetTheOtherExeName": lambda mu: OBJECTS + 0x800}),
]


def bandwidth(w, rnd):
    w.u64(0x1425A3090, INFO)
    w.u32(0x14430B458, 5)


def kilobits(mu):
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", S["rnd"].choice((0.0, 1.5, 512.25, 90000.0))))[0])


CASES += [stat("Live_RunBandwidthTest", **NONE, more=bandwidth, seeds=60, inputs=TASK_ARG,
               fakes={"bdBandwidthTestClient_getErrorCode": some(0, 0, 0, 5), "bdBandwidthTestClient_getStatus": some(7, 7, 7, 3), "bdBandwidthTestResults_getBandwidth": kilobits})]
