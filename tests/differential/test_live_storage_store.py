"""live/live_storage.cpp, Store MP: the stats buffers and the tasks around them, with test_live_stats_store.py's parts.

A task, its payload and the lists it fills in are made here; the callbacks in a payload are addresses in the exe whose
code is replaced (CALLBACKS), so which is called, and with what, is compared.
"""
import functools
import random
import struct

from unicorn import x86_const as X

import test_bg_unlockables as U
from auto import POOL
from harness import OBJECTS
from test_bg_unlockables import S, log, put, reg, text
from test_live_stats_store import RCX, RDX, R8, R9, TIME, also, bools, controller, dvars, location, stat

NET, OTHER, FILEOPS = 0x144295D90, 0x1442BE280, OBJECTS + 0x20000
TASK, NESTED, REMOTE, PAYLOAD, OUTPUT, TASKS = (OBJECTS + o for o in (0x2000, 0x2100, 0x2200, 0x4000, 0x6000, 0x7000))
ACTIVE, USERS, CLIENTS, USE_CLASS_SETS = 0x14300D550, 0x143051578, 0x141EF91E0, 0x1425A1F08
CALLBACKS = (0x140636190, 0x1406361A0, 0x1406361B0)
CPP = {"seeds": 300, "strings": (None, "popup_uploadingfile", "")}


def callback(result=(0,)):
    return lambda mu: S["rnd"].choice(result)


def call_backs(spec, result=(0,)):
    """fakes and observe for the payload's callbacks: what they take, as in auto()'s calls"""
    return {"fakes": {at: callback(result) for at in CALLBACKS}, "observe": {at: spec for at in CALLBACKS}}


def one_of(rnd, share=0.8):
    return rnd.choice(CALLBACKS) if rnd.random() < share else 0


def clients(w, rnd):
    w.write(CLIENTS, struct.pack("<6i", 0, rnd.choice((0, 3)), rnd.choice((0, 0, 0, 1)), 0, 0, 0))


def users(w, rnd):
    for i in range(2):
        w.write(USERS + 0x1170 * i - 8, struct.pack("<ii", rnd.choice((6, 6, 6, 5)), 0))
        w.u32(USERS + 0x1170 * i, rnd.choice((2, 2, 2, 2, 1, 0, 0xFFFFFFFF)))
        w.u64(USERS + 0x1170 * i + 0x1140, 0x900000000 + i)


def task(payload, null=True):
    """A finished task: its payload's bytes from payload(rnd)"""
    def more(w, rnd):
        clients(w, rnd)
        w.write(PAYLOAD, payload(rnd))
        w.write(TASK, bytes(0x60))
        w.u32(TASK + 0x14, rnd.choice((0, 0, 1)))
        w.u64(TASK + 0x40, NESTED)
        w.u64(TASK + 0x48, PAYLOAD if not null or rnd.random() < 0.9 else 0)
        w.u64(NESTED + 0x38, REMOTE)
        w.u32(REMOTE + 0x38, rnd.choice((0, 1, 2, 5, 9)))
        w.u32(REMOTE + 0x40, rnd.choice((0, 7, 50)))
        w.write(OUTPUT, bytes(rnd.randrange(256) for _ in range(0x200)))
        for i in range(2):
            w.write(NET + 0x284E8 * i + 0xC400, bytes(rnd.randrange(2) for _ in range(5)))
    return more


NUMBERS = {"bdRemoteTask_getNumResults": lambda mu: S["rnd"].choice((0, 1, 2, 5, 9)),
           "bdRemoteTask_getTotalNumResults": lambda mu: S["rnd"].choice((0, 7, 50))}
TASK_ARG = lambda rnd, a: [("q", TASK)]
TASK_OR_NONE = lambda rnd, a: [("q", rnd.choice((0,) + (TASK,) * 9))]


def summary(rnd):
    return struct.pack("<QQIxxxxQIIQiB3xQQ", rnd.getrandbits(64), 1, 2, 3, 4, 5, 6, 2, 0, one_of(rnd), one_of(rnd))


def search(rnd):
    return struct.pack("<iIIIIBxxxQQQQQQQQ", 2, rnd.choice((0, 0, 1)), 3, 4, 5, 0, 0, OUTPUT, 0, OUTPUT + 8, 0, OUTPUT + 16,
                       one_of(rnd), one_of(rnd))


def top_rated(rnd):
    out = bytearray(rnd.randrange(256) for _ in range(0x830))
    return bytes(out) + struct.pack("<QQQQQ", OUTPUT, OUTPUT + 8, OUTPUT + 0x10, one_of(rnd), one_of(rnd))


DESCRIPTORS = OBJECTS + 0x10000


def descriptors(rnd):
    cached = rnd.choice((0, 0, 1, 3))
    return struct.pack("<iIQiiQQBB6xQQ", 2, rnd.choice((0, 1, 4, 9)), 0, cached, 0, DESCRIPTORS + 0xA28 * cached, OUTPUT,
                       rnd.randrange(2), 0, one_of(rnd), one_of(rnd))


def read_file(rnd):
    out = bytearray(0xA90)
    struct.pack_into("<i", out, 0, 2)
    struct.pack_into("<Q", out, 0xA40, rnd.choice((0, OUTPUT, OUTPUT + 1)))
    struct.pack_into("<I", out, 0xA5C, rnd.choice((0, 5)))
    struct.pack_into("<Q", out, 0xA60, rnd.choice((0, 0, 77)))
    struct.pack_into("<QQ", out, 0xA80, one_of(rnd), one_of(rnd))
    return bytes(out)


def write_file(rnd):
    out = bytearray(0x80)
    struct.pack_into("<iiQ", out, 0, 3, 0, rnd.choice((0, OUTPUT, OUTPUT + 1)))
    struct.pack_into("<Q", out, 0x58, rnd.getrandbits(64))
    struct.pack_into("<QQ", out, 0x70, rnd.choice((0, CALLBACKS[0], CALLBACKS[0])), rnd.choice((0, CALLBACKS[1], CALLBACKS[1])))
    return bytes(out)


HTTP = {"dwFileShareGetLastHTTPError": lambda mu: S["rnd"].choice((0, 0, 1, 199, 200, 201, 299, 300, 404, 0xFFFFFFFF))}


def with_name(setup):
    """The menu's name the payloads above point to: one that isn't empty, then one that is"""
    return also(setup, lambda w, rnd: w.write(OUTPUT, b"a\0"))


def file_info(rnd, buffer=PAYLOAD + 0x400):
    """dwFileOperationInfo"""
    out = bytearray(rnd.randrange(256) for _ in range(0x150))
    struct.pack_into("<Q", out, 0, OUTPUT)
    struct.pack_into("<i", out, 0x20, rnd.choice((1000, 1000, 0, 1001)))
    struct.pack_into("<II", out, 0x30, rnd.choice((0, 9)), rnd.choice((0, 0x20, 0x33)))
    struct.pack_into("<Q", out, 0xE8, rnd.choice((0, buffer, buffer)))
    struct.pack_into("<iii", out, 0xF8, rnd.choice((0, 100, 5000)), rnd.choice((0, 100, 5000, 3000000)), rnd.randrange(6))
    struct.pack_into("<4B", out, 0x108, *(rnd.randrange(2) for _ in "abcd"))
    struct.pack_into("<QQii", out, 0x110, rnd.choice((0, OUTPUT, OUTPUT + 1)), buffer, 0x40, 0x99)
    struct.pack_into("<QQQQQ", out, 0x128, one_of(rnd), one_of(rnd), 0, 0, 0)
    return bytes(out)


def files(w, rnd):
    """The controllers' file operations, and one more record"""
    for i in range(2):
        w.u64(NET + 0x284E8 * i + 0x28418, FILEOPS + 0x4000 * i)
        w.write(FILEOPS + 0x4000 * i, bytes(rnd.randrange(256) for _ in range(0x100)) * 0x2E)
    w.write(PAYLOAD, file_info(rnd))
    w.write(OUTPUT, b"a\0")
    clients(w, rnd)


def active(definition):
    """The started tasks: up to three, some of this definition, controller and state"""
    def more(w, rnd):
        count = rnd.randrange(4)
        w.u64(ACTIVE, TASKS if count else 0)
        for i in range(count):
            w.write(TASKS + 0x60 * i, struct.pack("<QQiI", TASKS + 0x60 * (i + 1) if i + 1 < count else 0, rnd.choice(
                (definition, definition, definition + 0x30)), rnd.randrange(9), rnd.randrange(2)) + bytes(0x48))
            w.write(TASKS + 0x60 * i + 0x51, bytes([rnd.random() < 0.2]))
    return more


def create_task(mu):
    return 0 if S["rnd"].random() < 0.05 else TASKS + 0x400


def stats(w, rnd):
    """What the stats buffers' flags are"""
    for at in (NET, NET + 0xC405, NET + 0x1880A, NET + 0x284E8, NET + 0x284E8 + 0xC405, OTHER):
        w.write(at + 8, bytes([rnd.choice((0, 1, 2, 3, 8, 10, 0xFF))]))
        w.write(at + 0xC400, bytes(rnd.randrange(2) for _ in range(5)))
    for i in range(2):
        w.write(NET + 0x284E8 * i + 0x2840F, bytes(rnd.randrange(2) for _ in range(2)))


def clock(m, mu):
    S["clock"] = S.get("clock", 0) + S["rnd"].choice((0, 1, 200, 4000))
    mu.reg_write(X.UC_X86_REG_RAX, 100000 + S["clock"])


CLOCK = {"winmm.dll!timeGetTime": (clock, 0)}
SETTINGS = dvars(0x1425A1F30, 0x1425A1ED8, 0x1425A1F18)
SESSION = {"calls": {"bdLobbyService_getStatus": "i:q"},
           "fakes": {"bdLobbyService_getStatus": lambda mu: S["rnd"].choice((2, 2, 2, 2, 1))}}
FORMAT = {"dwRecordEventFormat": "iiss"}
NONE = {"stats": False}


def real_time(mu):
    log(struct.pack("<II", reg(mu, RCX) & 0xFFFFFFFF, reg(mu, R8) & 0xFF))


CASES = [
    stat("LiveStorage_GetStatsBufferWithCaller", **NONE, **CPP, more=also(stats, bools(0x1425A1F50)),
         observe={"Com_Error": "iss"}, fakes=U.RETURNS, inputs=lambda rnd, a: [rnd.choice((0, 1, -1)), location(rnd), rnd.randrange(2)]),
    stat("LiveStorage_FileShare_ReadSummarySuccess", **NONE, **CPP, more=task(summary, False), **call_backs("iq"), inputs=TASK_ARG),
    stat("LiveStorage_FileShare_ReadMetaDataByIDSuccess", **NONE, **CPP, more=task(descriptors), **call_backs("i"), inputs=TASK_ARG),
    stat("LiveStorage_KeyArchiveWriteComplete", **NONE, **CPP, more=task(lambda rnd: bytes(0x20) + struct.pack(
        "<QQ", one_of(rnd), one_of(rnd))), **call_backs("i"), inputs=TASK_OR_NONE),
    stat("LiveStorage_GetServerTimeComplete", **NONE, seeds=30, imports=TIME, inputs=TASK_ARG),
    stat("LiveStorage_FileShare_RemoveFileSuccess", **NONE, **CPP, more=task(lambda rnd: struct.pack(
        "<I4xQQ", rnd.randrange(9), one_of(rnd), one_of(rnd))), **call_backs("ii"), inputs=TASK_OR_NONE),
    stat("LiveStorage_UploadStatsCmd", **NONE, more=users, **SESSION),
    stat("LiveStorage_FileShare_SearchSuccess", **NONE, seeds=300, more=task(search, False),
         **{**call_backs("i"), "fakes": {**call_backs("i")["fakes"], **NUMBERS}}, inputs=TASK_ARG),
    stat("LiveStorage_GetUserFileListSuccess", **NONE, seeds=100, fakes=NUMBERS, more=task(summary), inputs=TASK_ARG),
    stat("LiveStorage_StatsReadyToWrite", **NONE, more=also(stats, bools(USE_CLASS_SETS)), inputs=lambda rnd, a: [rnd.randrange(2)]),
    stat("LiveStorage_StatsBackupFileNotFound", seeds=300, more=also(files, stats), calls={"LiveStorage_GetStatsBufferWithCaller": "q:iib"},
         stats=False, fakes={"LiveStorage_GetStatsBufferWithCaller": lambda mu: NET},
         inputs=lambda rnd, a: [rnd.randrange(2), ("q", PAYLOAD)]),
    stat("LiveStorage_RestoreCorrectPublicStatsState", **CPP, inputs=lambda rnd, a: [controller(rnd)]),
    stat("LiveStorage_WritePlayerStatsFailure", **CPP, more=task(summary), inputs=TASK_OR_NONE,
         fakes={"LiveStorage_StatsReadyToWrite": U.seldom}),
    stat("LiveStorage_IsPublicStatsCorrectState", seeds=500, more=stats, inputs=lambda rnd, a: [controller(rnd), location(rnd)],
         fakes={"LiveStorage_GetStatsBufferWithCaller": lambda mu: S["rnd"].choice((0, NET, OTHER, NET + 0xC405))}),
    stat("LiveStorage_FileShare_ReadTopRatedSuccess", **NONE, seeds=300, more=task(top_rated, False),
         **{**call_backs("i"), "fakes": {**call_backs("i")["fakes"], **NUMBERS}}, inputs=TASK_ARG),
    stat("LiveStorage_FileShare_LoadBlockSuccess", **NONE, seeds=300, more=task(descriptors, False),
         fakes=NUMBERS, inputs=TASK_ARG),
    stat("LiveStorage_SetupNestedTask", **NONE, seeds=500, more=users, calls=SESSION["calls"],
         fakes={**SESSION["fakes"], "TaskManager2_CreateTask": create_task},
         inputs=lambda rnd, a: [("q", 0x140914060), rnd.randrange(2), ("q", rnd.choice((0, TASKS, TASKS))), ("q", rnd.choice((0, PAYLOAD, PAYLOAD)))]),
    # 1405A4E4C: the clock's start, a second time
    stat("LiveStorage_TryFile", **NONE, seeds=600, imports=CLOCK, more=also(files, SETTINGS), inputs=lambda rnd, a: [("q", PAYLOAD + 0xF8)]),
    stat("LiveStorage_WriteUserFileFailure", **NONE, **CPP, more=with_name(task(lambda rnd: file_info(rnd))), observe=FORMAT, inputs=TASK_OR_NONE),
    stat("LiveStorage_WriteBackupStatsInternal", **NONE, seeds=300, more=also(files, dvars(0x1425A2FD0)),
         inputs=lambda rnd, a: [rnd.randrange(2), ("q", PAYLOAD), ("q", 0x140913CD0)]),
    stat("LiveStorage_ValidateWithDDL", seeds=300, inputs=lambda rnd, a: [controller(rnd), location(rnd)],
         fakes={"LiveStorage_GetStatsBufferWithCaller": lambda mu: S["rnd"].choice((0, NET, NET, OTHER))}),
    stat("LiveStorage_PlayerStatsFileNotFound", **NONE, seeds=300, more=also(files, stats),
         calls={"LiveStorage_GetStatsBufferWithCaller": "q:iib", "StoreLiveStatsReset": "v:ibi"},
         fakes={"LiveStorage_GetStatsBufferWithCaller": lambda mu: NET}, inputs=lambda rnd, a: [rnd.randrange(2), ("q", PAYLOAD)]),
    stat("LiveStorage_ReadDWFile", **NONE, seeds=300, more=files, inputs=lambda rnd, a: [rnd.randrange(2), ("q", PAYLOAD)]),
    stat("LiveStorage_BackupCorruptedStatsDecompressError", **NONE, seeds=200, more=also(users, files), inputs=lambda rnd, a: [
        rnd.randrange(2), ("q", rnd.choice((0, PAYLOAD, PAYLOAD))), rnd.choice((0, 5, -1)), b"badmpdatazlib011813\0"]),
    stat("LiveStorage_GetUserFileDecompressError", **NONE, seeds=300, more=with_name(task(file_info)), **call_backs("iq"), inputs=TASK_OR_NONE),
    stat("LiveStorage_ResetClassSets", **NONE, seeds=100, more=also(clients, stats, bools(USE_CLASS_SETS)), inputs=lambda rnd, a: [rnd.randrange(2)]),
    stat("LiveStorage_FileShare_ReadListing", **NONE, seeds=400, more=also(files, active(0x140913F40), lambda w, rnd: w.write(
        PAYLOAD, bytes(rnd.randrange(2 if i == 0x34C else 256) for i in range(0x368)))), inputs=lambda rnd, a: [rnd.randrange(2), ("q", PAYLOAD)]),
    stat("LiveStorage_FileShare_WriteSummary", **NONE, seeds=400, imports=TIME, more=also(files, active(0x140913E80)),
         calls={"Com_RealTimeFromTime": "v:ixb"}, inputs=lambda rnd, a: [rnd.randrange(2), ("q", PAYLOAD)]),
    stat("LiveStorage_FileShare_ReadFileSuccess", **NONE, seeds=500, more=with_name(task(read_file, False)),
         **{**call_backs("iq"), "fakes": {**call_backs("iq")["fakes"], **HTTP}}, inputs=TASK_ARG),
    stat("LiveStorage_FileShare_WriteFileSuccess", **NONE, seeds=500, more=with_name(task(write_file, False)),
         fakes={**HTTP, **call_backs("")["fakes"]}, observe={CALLBACKS[0]: "iq", CALLBACKS[1]: "i"}, inputs=TASK_ARG),
]

# The class sets' file, and the online service's clock
REF, SERVICE, RECORD = OBJECTS + 0xA000, OBJECTS + 0xB000, OBJECTS + 0xC000


def sets(w, rnd):
    w.write(NET + 0x24C0F, bytes(rnd.randrange(256) for _ in range(0x20)))
    w.u32(NET + 0x24C0F, 1000)
    w.u64(0x1425A1BA8, rnd.choice((0, PAYLOAD, PAYLOAD)))
    w.u32(PAYLOAD, 0x01020304)
    w.u32(PAYLOAD + 0x124, 0x100)


def server(w, rnd):
    w.u64(SERVICE + 0x100, CALLBACKS[0])
    for at in (REF, REF + 0x100):
        w.write(at, struct.pack("<QI", SERVICE + 0x100, rnd.choice((1, 2, 2))))
    w.write(RECORD, bytes(0x60))
    w.u64(RECORD + 0x38, rnd.choice((0, 0, REF + 0x100)))
    w.u64(ACTIVE, rnd.choice((0, RECORD + 0x100)))


def server_time(mu):
    put(reg(mu, RDX), struct.pack("<Q", S["rnd"].choice((0, REF, REF, REF))))
    return reg(mu, RDX)


def shared_summary(rnd):
    return struct.pack("<QQQQQQiB3xQQ", 77, 0, 0, 0, 0, 0, 0, rnd.randrange(2), one_of(rnd), 0)


CASES += [
    stat("LiveStorage_ReadClassSetsSuccessful", **NONE, more=sets, seeds=100, keep=("DDL_ResetAndAssociateBuffer",),
         fakes={"LUI_ChecksumContinue": lambda mu: S["rnd"].choice((1000, 1000, 0x12345678)), "DDL_AssociateBufferNonDestructive": lambda mu: S["rnd"].randrange(2)},
         inputs=lambda rnd, a: [0, ("q", PAYLOAD)]),
    stat("LiveStorage_SyncTime", **NONE, more=server, seeds=200, calls={"getServerTime@bdTitleUtilities": "q:qxq"}, observe={CALLBACKS[0]: "qi"},
         fakes={"LiveStorage_TryFile": lambda mu: S["rnd"].choice((0, 1, 1, 1, 1)), "dwGetTwitchService": lambda mu: S["rnd"].choice((0,) + (SERVICE,) * 6),
                "bdLobbyService_getTitleUtilities": lambda mu: S["rnd"].choice((0,) + (SERVICE,) * 6), "getServerTime@bdTitleUtilities": server_time,
                "TaskManager2_CreateTask": lambda mu: RECORD, CALLBACKS[0]: lambda mu: None}, inputs=lambda rnd, a: [controller(rnd)]),
    stat("LiveStorage_FileShare_WriteSummarySuccess", **NONE, more=task(shared_summary, null=False), seeds=100, imports=TIME, inputs=TASK_ARG,
         calls={"Com_RealTimeFromTime": "v:ixi"}, fakes={at: callback() for at in CALLBACKS}, observe={at: "iq" for at in CALLBACKS}),
]


# The day's settings, part by part
FFOTD, CHUNK, BASENAME = 0x1442DA690, 0x14304DA60, 0x140F47E28


def parts(w, rnd):
    users(w, rnd)
    w.write(BASENAME, b"ffotd_mp\0")
    w.write(FFOTD, bytes(rnd.randrange(256) for _ in range(0x50)) + struct.pack("<ii", rnd.choice((0, 0x100, 0x1FFFF)), 1))
    w.write(CHUNK, b"\x33" * 0x150)
    w.write(TASK, bytes(0x60))
    w.u64(ACTIVE, rnd.choice((0, TASK + 0x100)))


def part_name(mu):
    """_snprintf(name, 64, "%s.%02d", base, part)"""
    name = text(mu, reg(mu, R9)) + b".%02d" % (struct.unpack("<I", bytes(mu.mem_read(reg(mu, X.UC_X86_REG_RSP) + 0x28, 4)))[0] % 100)
    put(reg(mu, RCX), name + b"\0")
    return len(name)


CASES += [stat("LiveStorage_FetchFFOTDChunk", **NONE, more=parts, seeds=200, keep=("LiveStorage_SetupNestedTask",), calls={**SESSION["calls"], "snprintf": "i:qis"},
               fakes={**SESSION["fakes"], "snprintf": part_name, "LiveStorage_ReadDWFile": lambda mu: S["rnd"].choice((0, NESTED, NESTED, NESTED)), "TaskManager2_CreateTask": lambda mu: S["rnd"].choice((TASK, TASK, TASK, 0))},
               inputs=lambda rnd, a: [rnd.randrange(2), rnd.choice((0, 1, 7, 12))])]
