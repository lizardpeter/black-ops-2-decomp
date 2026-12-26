"""Reliable windows, reference cleanup, and bdUnicastConnection state transitions."""
from harness import OBJECTS
from test_service_lifecycle import get32

SELF = OBJECTS + 0x75000
WINDOW = SELF + 0x200
TABLE = WINDOW + 0x1000
LIST = TABLE + 0x100
A = LIST + 0x100
B = A + 0x100
QUEUE = B + 0x100
HEAD = QUEUE + 0x100
TAIL = HEAD + 0x100
DELETE = TAIL + 0x100
FAILED = DELETE + 16
DISCONNECTED = FAILED + 16
CLOSE = DISCONNECTED + 16
OK = CLOSE + 16
CASES = []


def setup(state, count, receive=False):
    def write(w):
        w.ptr(SELF, TABLE)
        w.ptr(SELF + 32, LIST)
        w.u32(SELF + 44, count)
        w.ptr(SELF + 120, WINDOW if count else 0)
        w.u32(SELF + 256, state)
        w.ptr(TABLE, DELETE)
        w.ptr(TABLE + 16, FAILED)
        w.ptr(TABLE + 24, DISCONNECTED)
        w.ptr(TABLE + 56, CLOSE)
        w.u32(OK, count & 1)
        for i, addr in enumerate((A, B)):
            w.ptr(LIST + 8 * i, addr)
            w.ptr(addr, TABLE)
            w.u32(addr + 8, i + 1)
        w.u32(WINDOW, state - 1)
        w.u32(WINDOW + 4, state + count)
        stride = 8 if receive else 24
        w.ptr(WINDOW + 16 + stride * 127, B)
        if count:
            w.ptr(WINDOW + 16 + stride, A)
        if receive:
            w.ptr(WINDOW + 0x428, B if count else 0)
        w.ptr(QUEUE, HEAD if count else 0)
        w.ptr(QUEUE + 8, TAIL if count == 2 else HEAD)
        w.u32(QUEUE + 16, count)
        w.ptr(HEAD, A)
        w.ptr(HEAD + 16, TAIL if count == 2 else 0)
        w.ptr(TAIL + 24, HEAD)
    return write


def add(name, ret, start=WINDOW, args=None):
    hooks = {"BdPlatformLog": ("issssit", lambda _: 0), "BdFree": ("q", lambda _: 0),
             "BdUnicastSendInit": ("q", lambda mu: get32(mu, OK)), "BdStopwatchStart": ("q", lambda _: 0),
             FAILED: ("qx", lambda _: 0), DISCONNECTED: ("qx", lambda _: 0),
             CLOSE: ("q", lambda _: 0), DELETE: ("qi", lambda _: 0)}
    states = range(-1, 9) if start == SELF else (0, 1, 127, 129)
    CASES.append({"name": "Bd" + name, "ret": ret,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": [start] + a, "setup": setup(s, n, "Receive" in name)}
                             for s in states for n in range(3) for a in (args or [[]])],
                  "fakes": {k: v[1] for k, v in hooks.items()},
                  "observe": {k: v[0] for k, v in hooks.items()}})


for kind in ("Send", "Receive"):
    add("ConstructReliable" + kind + "Window", "ptr")
    add("DestroyReliable" + kind + "Window", "void")
add("ConstructMessageFrame", "ptr")
add("ReliableSendWindowIsEmpty", "bool")
add("ReliableSendWindowSetTimeout", "void", args=[[("f", v)] for v in (0.0, -1.5, 0.3, 5.0)])
add("UnicastPopControlChunk", "void", QUEUE)
for method, result in (("Close", "void"), ("CallListenersDisconnect", "void"), ("Connect", "bool"),
                       ("Disconnect", "void"), ("GetStatus", "uint"), ("WindowsEmpty", "bool")):
    add("Unicast" + method, result, SELF)
