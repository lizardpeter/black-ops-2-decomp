"""Exercise bdStreamSocket with local stand-ins for each platform operation."""
from harness import OBJECTS
from test_service_lifecycle import get32, reg

SOCKET = OBJECTS + 0x7a000
ADDRESS = SOCKET + 0x100
RESULT = ADDRESS + 0x100
DATA = RESULT + 16
CASES = []


def state(handle, result):
    def write(w):
        w.u32(SOCKET, handle)
        w.write(ADDRESS, bytes(range(136)))
        w.u32(RESULT, result)
        w.u32(DATA, 0xabcdef)
    return write


def simulated(mu):
    return get32(mu, RESULT)


def connect(mu):
    # Mix the copied address and port into the result too.
    return simulated(mu) ^ get32(mu, reg(mu, 1)) ^ get32(mu, reg(mu, 1) + 128) ^ reg(mu, 2)


def add(method, ret, arguments, signature="", extra=None):
    hooks = extra or {}
    if signature:
        hooks["BdPlatformStream" + method] = signature, (lambda mu: simulated(mu) & 1) if method in ("Close", "IsConnected", "IsWritable") else simulated
    CASES.append({"name": "BdStreamSocket" + method, "ret": ret,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": [SOCKET] + a, "setup": state(h, r)}
                             for h in (-1, 123) for r in (-1, 0, 1, 37) for a in arguments],
                  "fakes": {k: v[1] for k, v in hooks.items()},
                  "observe": {k: v[0] for k, v in hooks.items()}})


add("Construct", "ptr", [[]])
add("Close", "void", [[]], "i", {"BdPlatformLog": ("issssit", lambda _: 0)})
add("Create", "bool", [[0], [1]], "b")
add("Connect", "int", [[ADDRESS]], extra={"BdConnectStream": ("ixi", connect),
                                         "BdDestroyLobbyAddress": ("q", lambda _: 0)})
add("IsConnected", "bool", [[]], "i")
add("IsWritable", "bool", [[DATA]], "iq")
for op in ("Send", "Receive"):
    add(op, "int", [[DATA, n] for n in (0, 32)], "iqi")
