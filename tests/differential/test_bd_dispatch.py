"""Connection store lifecycle and dispatcher short circuit behaviour."""
import struct

from harness import OBJECTS
from test_service_lifecycle import get32, reg

STORE = OBJECTS + 0x7c000
TABLE = STORE + 0x100
MESSAGE = TABLE + 0x100
CONNECTION = MESSAGE + 0x100
BUCKETS = CONNECTION + 0x100
LIST = BUCKETS + 0x100
A = LIST + 0x100
B = A + 0x100
PAIR = B + 16
REMAINING = PAIR + 16
STOP = REMAINING + 4
DELETE = STOP + 16
PROCESS = DELETE + 16
READ = PROCESS + 16
CASES = []


def state(count, refs):
    def write(w):
        w.ptr(TABLE, DELETE)
        w.ptr(TABLE + 8, PROCESS)
        w.ptr(TABLE + 24, READ)
        for obj in (MESSAGE, CONNECTION, A, B):
            w.ptr(obj, TABLE)
            w.u32(obj + 8, refs)
        w.ptr(PAIR, MESSAGE)
        w.ptr(PAIR + 8, CONNECTION)
        w.u32(STORE + 12, 2)
        w.ptr(STORE + 24, BUCKETS)
        w.ptr(STORE + 32, CONNECTION)
        w.u32(STORE + 40, count)
        w.ptr(STORE + 48, LIST)
        w.u32(STORE + 60, count)
        w.ptr(LIST, A)
        w.ptr(LIST + 8, B)
        w.u32(REMAINING, count)
        w.u32(STOP, refs - 1)
    return write


def read(mu):
    left = get32(mu, REMAINING)
    if left:
        mu.mem_write(REMAINING, struct.pack("<I", left - 1))
        mu.mem_write(reg(mu, 1), struct.pack("<Q", MESSAGE))
    return bool(left)


def process(mu):
    assert bytes(mu.mem_read(reg(mu, 1), 16)) == struct.pack("<QQ", MESSAGE, CONNECTION)
    return get32(mu, STOP)


def add(name, result, args):
    hooks = {"BdAllocate": ("q", lambda _: BUCKETS), "BdFree": ("q", lambda _: 0),
             "BdPlatformLog": ("issssit", lambda _: 0), DELETE: ("qi", lambda _: 0),
             READ: ("qx", read), PROCESS: ("qx", process)}
    CASES.append({"name": "Bd" + name, "ret": result, "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": a, "setup": state(n, r)} for a in args for n in range(3) for r in (1, 2)],
                  "fakes": {k: v[1] for k, v in hooks.items()},
                  "observe": {k: v[0] for k, v in hooks.items()}})


add("ConstructConnectionStore", "ptr", [[STORE]])
add("DestroyConnectionMap", "void", [[STORE + 8]])
add("DestroyDispatchArray", "void", [[STORE + 48]])
add("ConnectionStoreInit", "bool", [[STORE, router, TABLE] for router in (0, MESSAGE)])
add("ConstructDispatchMessage", "ptr", [[STORE, PAIR, PAIR + 8]])
add("DestroyDispatchMessage", "void", [[PAIR]])
add("DispatcherProcess", "void", [[STORE + 48, PAIR + 8]])
