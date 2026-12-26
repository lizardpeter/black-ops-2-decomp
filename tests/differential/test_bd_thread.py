"""Thread argument lifetime, platform failure paths and signed sequence comparisons."""
from harness import OBJECTS
from test_service_lifecycle import get32

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
THREAD = OBJECTS + 0x6b000
RUNNABLE = THREAD + 0x100
TABLE = RUNNABLE + 0x100
RUN = TABLE + 0x100
STOP = RUN + 16
DATA = STOP + 16
COPY = DATA + 0x100
FAIL = COPY + 0x100
CASES = []


def add(name, ret, inputs, hooks=None):
    hooks = hooks or {}
    CASES.append({"name": "Bd" + name, "ret": ret, "builds": STORES, "inputs": inputs,
                  "fakes": {k: pair[1] for k, pair in hooks.items()},
                  "observe": {k: pair[0] for k, pair in hooks.items()}})


def setup(running, data, runnable=True, fail=0):
    def write(w):
        w.write(THREAD, b"\xa5" * 64)
        w.ptr(THREAD, RUNNABLE if runnable else 0)
        w.ptr(THREAD + 8, DATA if data else 0)
        w.ptr(THREAD + 16, RUNNABLE)
        w.ptr(THREAD + 24, THREAD)
        w.u8(THREAD + 40, running)
        w.u32(THREAD + 44, 16384)
        w.u32(THREAD + 48, 5)
        w.ptr(RUNNABLE, TABLE)
        w.u8(RUNNABLE + 8, 1)
        w.ptr(TABLE + 8, RUN)
        w.ptr(TABLE + 16, STOP)
        w.write(DATA, bytes(range(64)))
        w.u32(FAIL, fail)
    return write


def simple(args):
    return [{"args": args, "setup": setup(run, data)} for run in (0, 1) for data in (0, 1)]


add("ConstructThread", "ptr", simple([THREAD, RUNNABLE, -2, 65536]))
add("ThreadIsRunning", "bool", simple([THREAD]))
add("ThreadProc", "int", simple([THREAD + 8]), {RUN: ("qq", lambda _: 0x12345678)})
add("ThreadStop", "void", simple([THREAD]), {STOP: ("q", lambda _: 0)})
for name, platform in (("ThreadJoin", "Join"), ("DeleteThread", "Close")):
    add(name, "void", simple([THREAD]), {"BdPlatformThread" + platform: ("q", lambda _: 0),
                                         "BdFree": ("q", lambda _: 0)})
add("ThreadStart", "bool",
    [{"args": [THREAD, DATA, size], "setup": setup(run, 1, runnable, fail)}
     for size in (0, 1, 64) for run, runnable in ((0, True), (1, True), (0, False)) for fail in range(3)],
    {"BdAllocate": ("q", lambda _: COPY),
     "BdPlatformThreadCreate": ("qqqiiq", lambda mu: int(get32(mu, FAIL) != 1)),
     "BdPlatformThreadResume": ("qqi", lambda mu: int(get32(mu, FAIL) != 2))})


def values(x, y):
    def write(w):
        w.u32(DATA, x)
        w.u32(DATA + 4, y)
    return write


NUMBERS = (0, 1, 63, 0x7fffffff, 0x80000000, 0xffffffff)
for name in ("NotEqual", "Less", "LessEqual", "Greater", "Subtract", "Add", "PostIncrement"):
    arithmetic = name in ("Subtract", "Add", "PostIncrement")
    args = [DATA, COPY] if arithmetic else [DATA, DATA + 4]
    if name in ("Add", "Subtract"):
        args.append(DATA + 4)
    add("SequenceNumber" + name, "ptr" if arithmetic else "bool",
        [{"args": args, "setup": values(x, y)} for x in NUMBERS for y in NUMBERS])
