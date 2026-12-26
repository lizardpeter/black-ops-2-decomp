"""Trace task-result field order, short reads and final buffer release."""
import struct

from harness import OBJECTS
from test_service_lifecycle import get32, reg

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
ONLINE = STORES[:2]
RESULT = OBJECTS + 0x50000
BUFFER = RESULT + 0x4000
REF = BUFFER + 0x100
VTABLE = REF + 0x100
DESTROY = VTABLE + 0x100
STEP = DESTROY + 0x100
FAIL = STEP + 4
BLOB = STEP + 0x200
TRACE = BLOB + 0x200


def state(name, fail, refs):
    def write(w):
        w.write(RESULT, bytes(range(256)) * 32)
        w.u8(RESULT + 8, 1)
        if name == "FileData":
            w.ptr(RESULT + 8, BLOB)
            w.u32(RESULT + 16, 64)
        if name == "RichPresenceInfo":
            w.u32(RESULT + 44, 17)
        w.ptr(REF, BUFFER)
        w.ptr(BUFFER, VTABLE)
        w.u32(BUFFER + 8, refs)
        w.ptr(VTABLE, DESTROY)
        w.u32(STEP, 0)
        w.u32(FAIL, fail)
    return write


WIDTH = {"Bool": 1, "UByte8": 1, "UInt16": 2, "UInt32": 4, "Int32": 4, "UInt64": 8, "Int64": 8, "Float32": 4}


def operation(kind, reading):
    def call(mu):
        step = get32(mu, STEP) + 1
        mu.mem_write(STEP, struct.pack("<I", step))
        ok = step != get32(mu, FAIL)
        dst = reg(mu, 1)
        if reading and kind == "Blob":
            capacity = get32(mu, reg(mu, 2))
            mu.mem_write(TRACE + step * 4, struct.pack("<I", capacity))
            if ok:
                mu.mem_write(reg(mu, 2), struct.pack("<I", min(capacity, 4)))
                mu.mem_write(dst, b"data"[:capacity])
        elif reading and ok:
            if kind == "String":
                mu.mem_write(dst, b"abc\0"[:reg(mu, 2) & 0xffffffff])
            else:
                mu.mem_write(dst, bytes([1 if kind == "Bool" else step]) * WIDTH[kind])
        return int(ok)
    return call


def codec(name, fields, builds=STORES, reading=True):
    calls = fields.split()
    prefix = "BdByteBufferRead" if reading else "BdByteBufferWrite"
    fakes = {prefix + kind: operation(kind, reading) for kind in calls}
    observe = {}
    for kind in calls:
        if kind == "Blob" and reading:
            # A session ID passes the address of a local length. Compare its value in TRACE.
            spec = "qqx" if name in ("SessionID", "ConsoleID") else "qqq"
        elif kind in ("String", "Blob"):
            spec = "qqi"
        elif reading and (name in ("PerformanceValue", "YouTubeRegistrationResult") or (name == "FileInfo" and kind == "Bool")):
            spec = "qx"  # local temporary, checked by its copy into the result
        elif kind == "Float32" and not reading:
            spec = "qf"
        elif reading:
            spec = "qq"
        else:
            spec = "q" + {1: "b", 2: "h", 4: "i", 8: "q"}[WIDTH[kind]]
        observe[prefix + kind] = spec
    if name in ("PerformanceValue", "StatsInfo", "VoteRankStatsInfo", "CategorizedRatingInfo", "ProfileInfo", "TeamInfo", "UCDAccountStatus"):
        fakes["BdPlatformLog"] = lambda _: 0
        observe["BdPlatformLog"] = "issssis"
    if reading:
        fakes[DESTROY] = lambda _: 0
        observe[DESTROY] = "qi"
    return {"name": "Bd" + name + ("Deserialize" if reading else "Serialize"),
            "builds": builds, "ret": "bool" if reading or name == "LeagueStatsInfo" else "void", "fakes": fakes, "observe": observe,
            "inputs": [{"args": [RESULT, REF if reading else BUFFER], "setup": state(name, fail, refs)}
                       for fail in range(len(calls) + 1) for refs in ((1, 2) if reading else (1,))]}


CASES = []
for kind, fields, builds in (("SessionID", "Blob", STORES), ("EventLogID", "UInt64", STORES),
                             ("BoolResult", "Bool", ONLINE), ("CounterValue", "UInt32 Int64", STORES),
                             ("GroupCount", "UInt32 UInt32", STORES)):
    CASES.extend((codec(kind, fields, builds), codec(kind, fields, builds, False)))

CASES.extend([
    codec("RichPresenceInfo", "Bool Blob", ONLINE),
    codec("RichPresenceInfo", "Blob", ONLINE, False),
    codec("TeamProfile", "UInt64", ONLINE),
    codec("LeagueSubdivisionHistoryResult", "UInt64 UInt64", ONLINE),
    codec("FileData", "Blob"),
    codec("FeatureBanInfo", "UInt64 UInt32"),
    codec("TeamMember", "UInt64 UInt64 String Bool UByte8", ONLINE),
    codec("UserInfo", "UInt64 String", ONLINE),
    codec("TimeStamp", "UInt32"),
    codec("TwitterAccount", "UInt64 String", ONLINE),
])

CASES.extend([
    codec("PerformanceValue", "UInt64 Int64"),
    codec("PerformanceValue", "UInt64 Int64", STORES, False),
    codec("StatsInfo", "UInt64 Int64 UInt64 String UInt32"),
    codec("StatsInfo", "UInt32 UInt64 UByte8 Int64", STORES, False),
    codec("FileInfo", "UInt32 UInt64 UInt32 UInt32 Bool UInt64 String"),
    codec("RatingInfo", "", ONLINE),
    codec("RatingInfo", "UInt64 UByte8", ONLINE, False),
    codec("CategorizedRatingInfo", "UInt64 UByte8 UInt16", ONLINE),
    codec("CategorizedRatingInfo", "UInt64 UByte8 UInt16", ONLINE, False),
    codec("ProfileInfo", "UInt64", ONLINE),
    codec("TeamInfo", "UInt64 String UInt64 UByte8", ONLINE),
    codec("UCDAccountStatus", "Bool Bool Bool Bool Bool Int32", ONLINE),
    codec("SubscriptionInfo", "UInt64 UInt32 UInt32 Int32 Bool", ONLINE),
    codec("LeagueTeamInfo", "UInt64 String Blob UInt32", ONLINE),
    codec("LeagueUserTeamResult", "UInt64 String Blob UInt32", ONLINE),
    codec("LeagueSubdivisionResult", "UInt64 UInt64 UInt64 Blob", ONLINE),
    codec("LeagueStatsInfo", "UInt64 UInt64 String UInt32 UInt32 Int64" + " Int32" * 8 + " Float32" * 3, ONLINE),
    codec("LeagueStatsInfo", "UInt64 UInt64 UByte8 UInt64" + " Int32" * 8 + " Float32" * 3, ONLINE, False),
])

CASES.extend([
    codec("ChannelInfo", "UInt64 UInt32 UInt32"),
    codec("YouTubeRegistrationResult", "UInt32"),
    codec("DMLInfo", "String String String String Float32 Float32"),
    codec("ConsoleID", "Blob"),
    codec("ConsoleID", "Blob", reading=False),
    codec("URL", "String UInt16 String UInt64", ONLINE),
])


def copy_state(fail, refs, has_source):
    def write(w):
        state("PreCopyResult", fail, refs)(w)
        w.ptr(RESULT + 8, BLOB if has_source else 0)
        w.ptr(BLOB, VTABLE)
        w.ptr(VTABLE + 8, DESTROY + 16)
    return write


def read_source(mu):
    # The nested reader consumes the extra reference from the outer reader.
    mu.mem_write(BUFFER + 8, struct.pack("<I", get32(mu, BUFFER + 8) - 1))
    return int(get32(mu, FAIL) != 3)


copy = codec("PreCopyResult", "String UInt32", ONLINE)
copy["fakes"][DESTROY + 16] = read_source
copy["observe"][DESTROY + 16] = "qx"
copy["inputs"] = [{"args": [RESULT, REF], "setup": copy_state(fail, refs, exists)}
                  for exists in (True, False) for refs in (1, 2) for fail in range(4)]
CASES.append(copy)

CASES.extend([
    codec("Tag", "UInt64 UInt64", ONLINE, False),
    codec("DMLHierarchicalInfo", "String String String String Float32 Float32" + " UInt32" * 5),
    codec("LeagueSubdivisionInfo", "UInt64 UInt64 UInt64 Bool UInt32 Blob", ONLINE),
    codec("VoteRankStatsInfo", "UInt64 Int64 UInt64 String UInt32 UInt64 String UInt32 UInt32", ONLINE),
    codec("VoteRankStatsInfo", "UInt32 UInt64 UByte8 Int64 UInt64 String UInt32 UInt32", ONLINE, False),
])


def tag_state(first, second):
    def write(w):
        w.ptr(RESULT + 8, first)
        w.ptr(RESULT + 16, second)
    return write


TAGS = (0, 9, 0x123456789abcdef0, 0xffffffffffffffff)
CASES.extend([
    {"name": "BdTagSet", "ret": "void", "builds": ONLINE,
     "inputs": [[RESULT, ("q", x), ("q", y)] for x in TAGS for y in TAGS]},
    {"name": "BdTagIsSerializable", "ret": "bool", "builds": ONLINE,
     "inputs": [{"args": [RESULT], "setup": tag_state(x, y)} for x in TAGS for y in TAGS]},
])

for name, builds, base in (("DMLHierarchicalInfo", STORES, "DMLInfo"),
                           ("VoteRankStatsInfo", ONLINE, "StatsInfo"),
                           ("Tag", ONLINE, "TaskResult")):
    for action in (("Construct",) if name == "Tag" else ("Construct", "Destroy", "Delete")):
        parent = "Bd" + ("Construct" if action == "Construct" else "Destroy") + base
        hooks = {parent: lambda _: RESULT}
        args = [[RESULT]]
        if action == "Delete":
            hooks["BdFree"] = lambda _: 0
            args = [[RESULT, i] for i in range(8)]
        CASES.append({"name": "Bd" + action + name, "builds": builds,
                      "ret": "void" if action == "Destroy" else "ptr",
                      "inputs": [{"args": a, "setup": state(name, 0, 2)} for a in args],
                      "fakes": hooks, "observe": {k: "q" for k in hooks}})


def stats_state(fail, exists, error):
    def write(w):
        state("StatsInfoEx", fail, 1)(w)
        w.ptr(RESULT + 24, BLOB if exists else 0)
        w.ptr(BLOB, VTABLE)
        w.ptr(VTABLE + 8, DESTROY + 16)
        w.ptr(BLOB + 16, 0x987654321)
        w.u32(TRACE, error)
    return write


def stats_read(mu):
    ok = operation("UInt32", True)(mu)
    if ok and get32(mu, STEP) == 2:
        mu.mem_write(reg(mu, 1), struct.pack("<I", get32(mu, TRACE)))
    return ok


stats = codec("StatsInfoEx", "UInt32 UInt32 UInt64", ONLINE)
stats["fakes"].update({"BdByteBufferReadUInt32": stats_read, DESTROY + 16: read_source})
stats["observe"][DESTROY + 16] = "qx"
stats["inputs"] = [{"args": [RESULT, REF], "setup": stats_state(f, exists, err)}
                   for f in range(4) for exists in (True, False) for err in (0, 17)]
CASES.append(stats)


def members_state(ids, names, fail):
    def write(w):
        state("LeagueTeamMemberInfo", fail, 1)(w)
        w.u32(TRACE, ids)
        w.u32(TRACE + 4, names)
    return write


def array_header(mu):
    step = get32(mu, STEP) + 1
    mu.mem_write(STEP, struct.pack("<I", step))
    index = 0 if reg(mu, 1) & 255 == 10 else 4
    if step == get32(mu, FAIL):
        return 0
    mu.mem_write(reg(mu, 2), bytes(mu.mem_read(TRACE + index, 4)))
    return 1


members = codec("LeagueTeamMemberInfo", "UInt64 String", ONLINE)
members["fakes"].update({"BdByteBufferReadArrayStart": array_header, "BdByteBufferArrayEnd": lambda _: 0})
members["observe"].update({"BdByteBufferReadArrayStart": "qbx", "BdByteBufferArrayEnd": "q"})
members["inputs"] = [{"args": [RESULT, REF], "setup": members_state(ids, names, f)}
                     for ids, names in ((0, 0), (1, 0), (2, 2), (15, 15), (16, 16), (17, 2))
                     for f in range(9)]
CASES.append(members)

for name, fields in (("TwitterUserAttribute", "UInt32 String"),
                     ("TwitterSearchResult", "String String String UInt32")):
    CASES.extend([codec(name, fields, ONLINE), codec(name, fields, ONLINE, False),
                  {"name": "Bd" + name + "SizeOf", "builds": ONLINE, "ret": "uint", "inputs": [[RESULT]]}])


def notification_int(mu):
    # The first call's destination is a temporary copied unconditionally.
    if not get32(mu, STEP):
        mu.mem_write(reg(mu, 1), struct.pack("<I", 0x11223344))
    return operation("UInt32", True)(mu)


notification = codec("Notification", "UInt32 UInt32 UInt64 UInt64 String UInt64 String UInt64 String")
notification["fakes"]["BdByteBufferReadUInt32"] = notification_int
notification["observe"]["BdByteBufferReadUInt32"] = "qx"
invite = codec("SessionInvite", "UInt64 String Blob Blob")
invite["observe"]["BdByteBufferReadBlob"] = "qqx"
invite["fakes"]["BdPlatformLog"] = lambda _: 0
invite["observe"]["BdPlatformLog"] = "issssis"
CASES.extend([notification, invite, {"name": "BdSessionInviteSizeOf", "builds": STORES,
                                     "ret": "uint", "inputs": [[RESULT]]}])
for method in ("ConstructSessionID", "ConstructSessionInvite", "DestroySessionInvite", "DeleteSessionInvite"):
    hook = "BdConstructTaskResult" if method.startswith("Construct") else "BdDestroyTaskResult"
    inputs = [[RESULT]]
    hooks = {hook: lambda mu: reg(mu, 0)}
    if method == "DeleteSessionInvite":
        inputs = [[RESULT, i] for i in range(8)]
        hooks["BdFree"] = lambda _: 0
    CASES.append({"name": "Bd" + method, "builds": STORES, "ret": "void" if method.startswith("Destroy") else "ptr",
                  "fakes": hooks, "observe": {h: "q" for h in hooks},
                  "inputs": [{"args": args, "setup": state(method, 0, 1)} for args in inputs]})
