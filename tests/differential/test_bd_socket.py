"""bdSocket address and port overloads, receive status and handle lifecycle."""
import struct

from harness import OBJECTS
from test_service_lifecycle import get32, reg

SOCKET = OBJECTS + 0x79000
ADDRESS = SOCKET + 0x100
RESULT = ADDRESS + 0x100
DATA = RESULT + 16
CASES = []


def setup(handle, result):
    def write(w):
        w.u32(SOCKET + 8, handle)
        w.write(ADDRESS, bytes(range(136)))
        w.u32(RESULT, result)
    return write


def status(mu):
    return get32(mu, RESULT)


def check_address(mu):
    return get32(mu, reg(mu, 1)) ^ reg(mu, 2) ^ status(mu)


def receive(mu):
    mu.mem_write(reg(mu, 1), bytes(reversed(range(132))))
    mu.mem_write(reg(mu, 2), struct.pack("<H", 3074))
    return status(mu)


def add(method, ret, args, hooks):
    CASES.append({"name": "BdSocket" + method, "ret": ret,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": [SOCKET] + a, "setup": setup(handle, result)}
                             for handle in (-1, 17) for result in (-5, -1, 0, 1, 28) for a in args],
                  "fakes": {k: v[1] for k, v in hooks.items()},
                  "observe": {k: v[0] for k, v in hooks.items()}})


add("Create", "bool", [[a, b, c] for a in range(2) for b in range(2) for c in range(2)],
    {"BdPlatformSocketCreate": ("bb", status), "BdPlatformLog": ("issssit", lambda _: 0)})
add("Close", "bool", [[]], {"BdPlatformCloseSocket": ("q", lambda mu: status(mu) & 1)})
bind = {"BdPlatformSocketBind": ("qxi", check_address)}
add("BindAddress", "int", [[ADDRESS]], bind)
add("BindPort", "int", [[0], [65535], [3074]], bind)
packets = [[ADDRESS, DATA, size] for size in (0, 32)]
add("SendTo", "int", packets, {"BdSendTo": ("ixiqi", check_address)})
add("ReceiveFrom", "int", packets, {"BdPlatformSocketReceiveFrom": ("ixxqi", receive)})
