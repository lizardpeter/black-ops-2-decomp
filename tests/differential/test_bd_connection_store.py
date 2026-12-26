"""Listener order and live array size, address handle ownership and status."""
import struct

from harness import OBJECTS
from test_service_lifecycle import get32, reg

SELF = OBJECTS + 0x81000
TABLE = SELF + 0x500
ADDR = TABLE + 0x100
HANDLE = ADDR + 0x100
LIST = HANDLE + 0x100
DELETE = LIST + 0x100
CONNECTED = DELETE + 16
DISCONNECTED = CONNECTED + 16
REF = DISCONNECTED + 16
SHRINK = REF + 8
CASES = []


def setup(status, refs, size=2, shrink=0):
    def write(w):
        w.write(SELF, b"\xa5" * 0x60)
        w.ptr(SELF + 16, ADDR if refs else 0)
        w.ptr(SELF + 24, HANDLE if refs else 0)
        w.ptr(SELF + 32, LIST)
        w.u32(SELF + 44, size)
        w.u32(SELF + 52, status)
        w.ptr(TABLE, DELETE)
        w.ptr(TABLE + 8, CONNECTED)
        w.ptr(TABLE + 24, DISCONNECTED)
        w.ptr(REF, ADDR)
        w.u32(SHRINK, shrink)
        for i, addr in enumerate((ADDR, HANDLE)):
            w.ptr(addr, TABLE)
            w.u32(addr + 8, refs)
            w.ptr(LIST + i * 8, addr)
    return write


def listener(mu):
    ptr, = struct.unpack("<Q", mu.mem_read(reg(mu, 1), 8))
    if get32(mu, SHRINK):
        mu.mem_write(ptr + 44, bytes(4))
    return 0


def add(name, ret, args, events=False):
    hooks = {DELETE: ("qi", lambda _: 0), "BdFree": ("q", lambda _: 0),
             CONNECTED: ("qx", listener), DISCONNECTED: ("qx", listener)}
    inputs = [{"args": [SELF] + a, "setup": setup(state, refs)}
              for a in args for state in range(5) for refs in (0, 1, 2)]
    if events:
        inputs += [{"args": [SELF], "setup": setup(state, 1, size, 1)}
                   for state in (1, 3) for size in (0, 1, 2)]
    CASES.append({"name": "Bd" + name, "ret": ret, "inputs": inputs,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "fakes": {k: v[1] for k, v in hooks.items()},
                  "observe": {k: v[0] for k, v in hooks.items()}})


add("ConstructConnection", "ptr", [[]])
add("DestroyConnection", "void", [[]])
add("DeleteConnection", "ptr", [[n] for n in (0, 1, 4, 5)])
add("ConnectionClose", "void", [[]])
add("ConnectionConnect", "bool", [[]])
add("ConnectionDisconnect", "void", [[]])
add("ConnectionGetStatus", "uint", [[]])
add("ConnectionSetAddressHandle", "void", [[REF], [SELF + 24], [SELF + 16]])
add("ConnectionNotifyListeners", "void", [[]], events=True)
add("ConstructConnectionStoreConfig", "ptr", [[]])
add("ResetConnectionStoreConfig", "void", [[]])
add("LobbySetEventHandler", "void", [[0], [ADDR]])
