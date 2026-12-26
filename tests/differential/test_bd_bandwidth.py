"""bdBandwidthTestClient with local socket hooks, result cursors and partial reply reads."""
import struct

from harness import OBJECTS
from test_service_lifecycle import get32, reg

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
CLIENT = OBJECTS + 0x8c000
TABLE = CLIENT + 0x100
DATA = TABLE + 0x100
REF = DATA + 0x100
TASK = REF + 0x100
DESTROY = TASK + 0x100
CREATE = DESTROY + 16
CLOSE = CREATE + 16
OK = CLOSE + 16
FAIL = OK + 4
STEP = FAIL + 4
CODE = STEP + 4
CASES = []


def state(init=0, ok=1, refs=1, fail=0, code=0):
    def write(w):
        w.write(CLIENT, b"\xa5" * 0xb0)
        w.ptr(CLIENT, TABLE)
        w.u32(CLIENT + 8, 3)
        w.ptr(CLIENT + 16, TASK if refs else 0)
        w.ptr(CLIENT + 88, DATA if ok else 0)
        w.u32(CLIENT + 120, init)
        w.ptr(TABLE, DESTROY)
        w.ptr(TABLE + 8, CREATE)
        w.ptr(TABLE + 48, CLOSE)
        w.ptr(REF, TASK)
        w.ptr(TASK, TABLE)
        w.u32(TASK + 8, refs)
        w.u32(OK, ok)
        w.u32(FAIL, fail)
        w.u32(STEP, 0)
        w.u32(CODE, code)
    return write


def inputs(args):
    return [{"args": [CLIENT] + a, "setup": state(init, ok, refs)}
            for init in (0, 1) for ok in (0, 1) for refs in (0, 1, 2) for a in args]


def add(name, ret, tests, hooks=None):
    hooks = hooks or {}
    CASES.append({"name": name, "ret": ret, "inputs": tests, "builds": STORES,
                  "fakes": {k: v[1] for k, v in hooks.items()},
                  "observe": {k: v[0] for k, v in hooks.items()}})


def read(mu):
    step = get32(mu, STEP) + 1
    mu.mem_write(STEP, struct.pack("<I", step))
    mu.mem_write(reg(mu, 1), struct.pack("<I", step * 31))
    return get32(mu, CODE) if step == get32(mu, FAIL) else 1


for name in ("Socket", "BandwidthTestClient", "BandwidthResults"):
    add("BdConstruct" + name, "ptr", inputs([[]]))
add("BdResetBandwidthResults", "void", inputs([[]]))
close = {"BdPlatformCloseSocket": ("q", lambda _: 1)}
add("BdDestroySocket", "void", inputs([[]]), close)
add("BdDeleteSocket", "ptr", inputs([[f] for f in (0, 1, 4, 5)]), dict(close, BdFree=("q", lambda _: 0)))
log = {"BdPlatformLog": ("issssit", lambda _: 0)}
add("BdBandwidthTestInit", "bool", inputs([[DATA]]), {**log, CREATE: ("qbbb", lambda mu: get32(mu, OK))})
add("bdBandwidthTestClient_quit", "void", inputs([[]]), {**log, CLOSE: ("q", lambda mu: get32(mu, OK))})
add("bdBandwidthTestClient_stop", "void", inputs([[]]),
    {**log, DESTROY: ("qi", lambda _: 0), "BdFree": ("q", lambda _: 0)})
add("BdBandwidthResultsSerialize", "bool",
    [{"args": [CLIENT, data, n], "setup": state()} for n in range(22) for data in (0, DATA)], log)
add("BdBandwidthResultsDeserialize", "bool",
    [{"args": [CLIENT, REF], "setup": state(refs=refs, fail=f, code=c)}
     for refs in (1, 2) for f in range(6) for c in (0, 2)],
    {"BdByteBufferRead": ("qxi", read), DESTROY: ("qi", lambda _: 0)})
