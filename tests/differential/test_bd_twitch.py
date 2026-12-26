"""Local task-buffer dispatch only. All service operations use test doubles."""
import struct

from harness import OBJECTS
from test_service_lifecycle import get32, reg

SELF = OBJECTS + 0x80000
OUT = SELF + 0x100
BUFFER = OUT + 0x100
TABLE = BUFFER + 0x100
DELETE = TABLE + 16
ERROR = DELETE + 16
TASK = ERROR + 16
CASES = []


def setup(error, count):
    def write(w):
        w.ptr(SELF, 0x11223344)
        w.ptr(OUT, 0x8765)
        w.ptr(BUFFER, TABLE)
        w.ptr(TABLE, DELETE)
        w.u32(ERROR, error)
        w.u32(BUFFER + 8, count)
    return write


def start(mu):
    assert bytes(mu.mem_read(OUT, 8)) == bytes(8)
    assert bytes(mu.mem_read(reg(mu, 2), 8)) == struct.pack("<Q", BUFFER)
    mu.mem_write(OUT, struct.pack("<Q", TASK))
    return get32(mu, ERROR)


hooks = {"BdAllocate": ("q", lambda _: BUFFER), "BdConstructTaskByteBuffer": ("qib", lambda _: BUFFER),
         "BdInitializeTaskBuffer": ("xbb", lambda _: 0), "BdStartRemoteTask": ("qqx", start),
         "BdSetRemoteTaskResult": ("qqi", lambda _: 0), "BdPlatformLog": ("issssit", lambda _: 0),
         DELETE: ("qi", lambda _: 0)}
for method, args in (("GetUserInfo", [[0], [TASK + 128]]), ("UnlinkAccount", [[]])):
    CASES.append({"name": "BdTwitch" + method, "ret": "ptr", "builds": ["t6mp_msstore", "t6zm_msstore"],
                  "inputs": [{"args": [SELF, OUT] + a, "setup": setup(error, count)}
                             for error in (0, 7, 255) for count in (0, 1) for a in args],
                  "fakes": {k: v[1] for k, v in hooks.items()},
                  "observe": {k: v[0] for k, v in hooks.items()}})
