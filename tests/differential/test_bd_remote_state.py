"""Remote task state changes, ownership, ordinary and deferred reply parsing."""
import struct

from harness import OBJECTS
from test_service_lifecycle import reg, get32

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
TASK = OBJECTS + 0x58000
REPLY = TASK + 0x100
REF = REPLY + 0x100
VTABLE = REF + 0x100
DESTROY = VTABLE + 0x100
READ = DESTROY + 16
ERROR = READ + 16
FAIL = ERROR + 4


def state(refs, error=0, fail=0):
    def setup(w):
        w.write(TASK, b"\xa5" * 0x60)
        w.ptr(TASK, VTABLE)
        w.ptr(VTABLE, DESTROY)
        w.ptr(VTABLE + 32, READ)
        w.ptr(TASK + 32, REPLY if refs else 0)
        w.ptr(REF, REPLY if refs else 0)
        w.ptr(REPLY, VTABLE)
        w.u32(REPLY + 8, refs)
        w.u32(ERROR, error)
        w.u32(FAIL, fail)
    return setup


def case(name, args, ret="void", fakes=None, observe=None, builds=STORES):
    return {"name": "Bd" + name, "builds": builds, "ret": ret,
            "inputs": [{"args": a, "setup": state(n)} for a in args for n in (0, 1, 3)],
            "fakes": fakes or {}, "observe": observe or {}}


def clock(mu):
    return 0x123456789abc


CASES = [
    case("ConstructRemoteTask", [[TASK]], "ptr"),
    case("DeleteRemoteTask", [[TASK, f] for f in range(8)], "ptr",
         {DESTROY: lambda _: 0, "BdDestroyReferencable": lambda _: 0, "BdFree": lambda _: 0},
         {DESTROY: "qi", "BdDestroyReferencable": "q", "BdFree": "q"}),
    case("StopwatchStart", [[TASK]], fakes={"BdClockMicroseconds": clock},
         observe={"BdClockMicroseconds": ""}),
    case("RemoteTaskStart", [[TASK, ("f", n)] for n in (-2.5, 0, 1.25, 300)],
         fakes={"BdClockMicroseconds": clock, DESTROY: lambda _: 0},
         observe={"BdClockMicroseconds": "", DESTROY: "qi"}),
    case("RemoteTaskCancelTask", [[TASK]]),
    case("RemoteTaskGetByteResults", [[TASK, REF + 8]], "ptr"),
    case("RemoteTaskSetTaskResultList", [[TASK, p, n] for p in (REF, 0) for n in (0, 1, 0xffffffff)],
         builds=STORES[:2]),
]


def read_int(step, fmt, value):
    def read(mu):
        if get32(mu, FAIL) == step:
            return 0
        mu.mem_write(reg(mu, 1), struct.pack(fmt, value if value is not None else get32(mu, ERROR)))
        return 1
    return read


def deserialize(mu):
    mu.mem_write(REPLY + 8, struct.pack("<I", get32(mu, REPLY + 8) - 1))
    return int(get32(mu, FAIL) != 4)


for deferred in (False, True):
    fakes = {DESTROY: lambda _: 0, READ: deserialize, "BdPlatformLog": lambda _: 0,
             "BdByteBufferReadUInt32": read_int(2, "<I", None)}
    observe = {DESTROY: "qi", READ: "qx", "BdPlatformLog": "issssit", "BdByteBufferReadUInt32": "qx"}
    if not deferred:
        fakes["BdByteBufferReadUInt64"] = read_int(1, "<Q", 0xaabbccdd11223344)
        fakes["BdByteBufferReadUByte8"] = read_int(3, "<B", 9)
        observe.update({"BdByteBufferReadUInt64": "qq", "BdByteBufferReadUByte8": "qx"})
    CASES.append({"name": "BdRemoteTaskHandle" + ("Async" if deferred else "") + "TaskReply",
                  "ret": "void", "builds": STORES, "fakes": fakes, "observe": observe,
                  "inputs": [{"args": [TASK, REF], "setup": state(refs, error, fail)}
                             for refs in (1, 2) for error in (0, 200, 8001, 0xffffffff)
                             for fail in ((0, 2, 4) if deferred else range(5))]})
