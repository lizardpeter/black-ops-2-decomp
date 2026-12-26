"""bdGetHostByName state transitions with deterministic clock, thread and resolver hooks."""
import struct

from harness import OBJECTS
from test_service_lifecycle import get32

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
SELF = OBJECTS + 0x7c000
NAME = SELF + 0x400
THREAD = NAME + 0x100
OUT = THREAD + 0x100
COUNT = OUT + 0x100
CASES = []


def state(status=0, count=2, thread=True, timeout=10.0):
    def setup(w):
        w.write(SELF, bytes(range(256)) * 3)
        w.write(NAME, b"test.invalid\0")
        w.write(OUT, b"\x55" * 132)
        w.u32(SELF + 24, status)
        w.ptr(SELF + 32, THREAD if thread else 0)
        w.f32(SELF + 40, timeout)
        w.u32(SELF + 0x23c, count)
        w.u32(SELF + 0x244, 16384)
        w.u32(COUNT, count)
    return setup


def inputs(args):
    return [{"args": [SELF] + a, "setup": state(status, count, thread)}
            for a in args for status in (0, 1, 2, 6) for count, thread in ((0, False), (2, True), (4, True))]


def add(name, ret, tests, hooks=None):
    hooks = dict(hooks or {}, BdPlatformLog=("issssit", lambda _: 0))
    CASES.append({"name": "Bd" + name, "builds": STORES, "ret": ret, "inputs": tests,
                  "observe": {k: v[0] for k, v in hooks.items()},
                  "fakes": {k: v[1] for k, v in hooks.items()}})


TIMEOUTS = (0.5, 1.0, 10.0, 40.0, 40.25)
add("ConstructHostLookupConfig", "ptr", [[SELF]])
add("HostLookupCheckConfig", "void", [{"args": [SELF + 40], "setup": state(timeout=x)} for x in TIMEOUTS])
add("ConstructHostLookup", "ptr", inputs([[0], [16384]]))
for action in ("GetStatus", "GetNumAddresses", "Cancel"):
    add("HostLookup" + action, "void" if action == "Cancel" else "uint", inputs([[]]))
add("HostLookupGetAddressAt", "ptr", inputs([[OUT, i] for i in (0, 1, 2, 3, 4, 0xffffffff)]))
add("HostLookupRun", "int", inputs([[NAME]]),
    {"BdGetHostByName": ("sqi", lambda mu: get32(mu, COUNT))})
add("HostLookupPump", "void", [{"args": [SELF], "setup": state(status, timeout=x)}
                               for status in (0, 1, 2) for x in TIMEOUTS],
    {"BdStopwatchElapsed": ("q", lambda _: 10.0)})
add("HostLookupStart", "bool", inputs([[NAME, struct.unpack("<I", struct.pack("<f", x))[0]] for x in TIMEOUTS]),
    {"BdAllocate": ("q", lambda _: THREAD), "BdClockMicroseconds": ("", lambda _: 0x12345678),
     "BdThreadStart": ("qsq", lambda mu: int(get32(mu, COUNT) > 0))})
close = {"BdThreadJoin": ("q", lambda _: 0), "BdDeleteThread": ("q", lambda _: 0),
         "BdDestroyRunnable": ("q", lambda _: 0)}
add("HostLookupQuit", "void", inputs([[]]), close)
add("DestroyHostLookup", "void", inputs([[]]), close)
add("DeleteHostLookup", "ptr", inputs([[i] for i in (0, 1, 4, 5)]), dict(close, BdFree=("q", lambda _: 0)))
