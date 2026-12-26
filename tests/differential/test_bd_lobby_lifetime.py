"""Lobby lifecycle, callback argument forwarding and reference release."""
from harness import OBJECTS
from test_service_lifecycle import get32, reg

SELF = OBJECTS + 0x7b000
TABLE = SELF + 0x500
REF = TABLE + 0x100
CONNECTION = REF + 16
DESTROY = CONNECTION + 0x100
UPDATE = DESTROY + 16
CHANNEL = UPDATE + 16
MEMBER = CHANNEL + 0x100
COPY = MEMBER + 0x100
CASES = []


def setup(count):
    def write(w):
        w.write(SELF, b"\xa5" * 0x4c0)
        w.ptr(SELF, TABLE)
        w.ptr(SELF + 0x408, CONNECTION if count else 0)
        w.ptr(TABLE, DESTROY)
        w.ptr(TABLE + 40, UPDATE)
        w.ptr(REF, CONNECTION if count else 0)
        w.ptr(CONNECTION, TABLE)
        w.u32(CONNECTION + 8, count)
        w.write(CHANNEL, bytes(range(136)))
        w.write(MEMBER, bytes(reversed(range(88))))
    return write


def save_name(mu):
    mu.mem_write(COPY, bytes(mu.mem_read(reg(mu, 3), 64)))
    return 0


def connect(mu):
    mu.mem_write(COPY, bytes(mu.mem_read(reg(mu, 1), 136)))
    return get32(mu, CONNECTION + 8) & 1


def add(name, ret, args, hooks=None):
    hooks = hooks or {}
    CASES.append({"name": "Bd" + name, "ret": ret,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": [SELF] + a, "setup": setup(c)} for c in (0, 1, 2) for a in args],
                  "fakes": {k: v[1] for k, v in hooks.items()},
                  "observe": {k: v[0] for k, v in hooks.items()}})


pointer = ("q", lambda _: 0)
destroy = ("qi", lambda _: 0)
reset = {"BdLobbyResetService": pointer}
add("ConstructLobbyService", "ptr", [[]])
add("DeleteLobbyService", "ptr", [[f] for f in (0, 1, 4, 5)],
    {**reset, DESTROY: destroy, "BdDestroyHostLookup": pointer, "BdDestroyLobbyAddress": pointer, "BdFree": pointer})
add("LobbyConnectAddress", "bool", [[CHANNEL, auth, f] for auth in (0, MEMBER) for f in (0, 255)],
    {"BdLobbyServiceConnect": ("qxqiib", connect), "BdDestroyLobbyAddress": pointer})
add("LobbyDisconnect", "void", [[]], {**reset, "BdLobbyDisconnectConnection": pointer})
add("LobbyOnDisconnect", "void", [[REF]], {"BdPlatformLog": ("issssit", lambda _: 0), DESTROY: destroy})
add("LobbyChannelUpdate", "void", [[CHANNEL, MEMBER, f] for f in (0, 1, 255)], {UPDATE: ("qqqxb", save_name)})
add("LobbyNotifyLeave", "void", [[123, CHANNEL]])
