"""bdRemoteTaskManager bucket allocation, cleanup and pending task cancellation."""
import struct

from harness import OBJECTS
from test_service_lifecycle import get32

SELF = OBJECTS + 0x71000
TABLE = SELF + 0x100
DELETE = TABLE + 16
REF = DELETE + 16
CONNECTION = REF + 16
ALLOC = CONNECTION + 0x100
POOL = ALLOC + 0x100
TASK = POOL + 0x200
HEAD = TASK + 0x100
CASES = []


def setup(count):
    def write(w):
        w.write(SELF, b"\xa5" * 120)
        w.ptr(TABLE, DELETE)
        w.ptr(REF, CONNECTION if count else 0)
        w.ptr(SELF + 96, CONNECTION if count else 0)
        w.ptr(CONNECTION, TABLE)
        w.u32(CONNECTION + 8, count)
        w.u32(ALLOC, 0)
        w.write(POOL, b"\xdd" * 128)
        w.ptr(SELF + 8, HEAD if count else 0)
        w.ptr(SELF + 16, HEAD if count else 0)
        w.u32(SELF + 24, int(count > 0))
        w.ptr(HEAD, TASK)
        w.ptr(TASK, TABLE)
        w.u32(TASK + 8, count)
        for i in range(2):
            obj = SELF + 32 * (i + 1)
            buckets = POOL + i * 64
            entry = POOL + 128 + 128 * i
            w.u32(obj, count)
            w.u32(obj + 4, 4)
            w.ptr(obj + 16, buckets)
            w.write(buckets, bytes(32))
            if count:
                w.ptr(buckets + 16, entry)
            for n in range(count):
                item = entry + n * 32
                w.ptr(item, item + 64)
                w.ptr(item + 64, TABLE)
                w.u32(item + 72, n + 1)
                w.ptr(item + 16, item + 32 if n + 1 < count else 0)
    return write


def allocate(mu):
    cursor = get32(mu, ALLOC)
    mu.mem_write(ALLOC, struct.pack("<I", cursor + 64))
    return POOL + cursor


def add(name, ret, args):
    CASES.append({"name": "Bd" + name, "ret": ret,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": a, "setup": setup(n)} for n in range(3) for a in args],
                  "fakes": {"BdAllocate": allocate, "BdFree": lambda _: 0, DELETE: lambda _: 0},
                  "observe": {"BdAllocate": "q", "BdFree": "q", DELETE: "qi"}})


add("RoundUpPowerOfTwo", "uint", [[n] for n in (0, 1, 2, 3, 4, 5, 65537, 0x80000000, 0x80000001, 0xffffffff)])
add("ConstructRemoteTaskManager", "ptr", [[SELF, REF, f] for f in (0, 1)])
add("DeleteRemoteTaskManager", "ptr", [[SELF, f] for f in (0, 1, 4, 5)])
add("DestroyAsyncTasks", "void", [[SELF + 32]])
add("ClearAsyncResults", "void", [[SELF + 64]])
