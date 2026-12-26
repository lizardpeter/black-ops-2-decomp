"""Platform IPv4 text conversion and port suffix accounting with local WinSock models."""
from unicorn import x86_const as x86

from harness import OBJECTS
from test_service_lifecycle import reg

SELF = OBJECTS + 0x7d000
TEXT = SELF + 0x100
OUT = TEXT + 0x100
STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
CASES = []


def parse(machine, mu):
    family, text, dest = (reg(mu, i) for i in range(3))
    valid = mu.mem_read(text, 1)[0] == ord("1")
    machine.observed.append(("parse", family, text, dest))
    if valid:
        mu.mem_write(dest, b"\x7f\0\0\1")
    mu.reg_write(x86.UC_X86_REG_RAX, int(valid))


def display(machine, mu):
    family, src, dest, size = (reg(mu, i) for i in range(4))
    machine.observed.append(("display", family, src, dest, size))
    text = b"127.0.0.1\0"
    if size >= len(text):
        mu.mem_write(dest, text)
    mu.reg_write(x86.UC_X86_REG_RAX, dest if size >= len(text) else 0)


def state(valid):
    def write(w):
        w.write(SELF, b"\xa5" * 136)
        w.u32(SELF, 0x0100007f if valid else 0xff00ff00)
        w.write(TEXT, b"127.0.0.1\0" if valid else b"invalid\0")
        w.write(OUT, b"\x55" * 64)
    return write


def add(name, result, args):
    port = name == "AddrToString"
    CASES.append({"name": "Bd" + name, "ret": result, "builds": STORES[:2] if port else STORES,
                  "inputs": [{"args": [SELF] + a, "setup": state(v)} for a in args for v in (0, 1)],
                  "imports": {"ws2_32.dll!inet_pton": (parse, 0), "ws2_32.dll!inet_ntop": (display, 0)},
                  "fakes": {"BdFormatAuthRequest": lambda mu: 6 if reg(mu, 1) > 6 else -1} if port else {},
                  "observe": {"BdFormatAuthRequest": "qqsi"} if port else {}})


add("ConstructPlatformAddressText", "ptr", [[TEXT]])
add("PlatformSetAddressText", "void", [[TEXT]])
add("InetAddrSetText", "void", [[TEXT]])
for kind in ("PlatformAddress", "InetAddr", "Addr"):
    add(kind + "ToString", "uint64", [[OUT, n] for n in (0, 1, 9, 10, 15, 16, 64)])
