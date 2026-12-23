"""qcommon/common.cpp, Store build: Com_ErrorAbort, and the warnings com_statmon shows on the screen (1403B6FA0)."""
import struct

from store_globals import at
from test_dvar_store import DVAR, STRINGS, argument, begin, called, one, record, some, state, text
from unicorn import x86_const as X

# looked up when a case runs: not all of them are identified in the other Store builds
STATMON, WARNINGS, COUNT, LOADED = 0x141F04920, 0x144056070, 0x144056150, 0x142CB7DC4
CLOCK_SET, CLOCK_BASE, RGP = 0x14449E974, 0x1421E448C, 0x14282E600


def sys_error(mu):
    record(b"Sys_Error", text(mu, argument(mu, 0)), text(mu, argument(mu, 1)))
    state["m"].end_call()


def message(w, rnd):
    begin(w, rnd)
    w.write(at(0x141F03840), rnd.choice((b"", b"an error", b"100% of %s")) + b"\0")


def warnings(w, rnd):
    begin(w, rnd)
    w.u64(at(STATMON), rnd.choice((0,) + (DVAR,) * 9))
    kind = rnd.choice((1, 1, 1, 8))
    w.write(DVAR + 0x18, struct.pack("<I", kind))
    w.write(DVAR + 0x20, bytes((rnd.choice((0, 1, 1, 1, 7)),)) + rnd.randbytes(7) if kind == 1 else struct.pack("<Q", STRINGS + 0x700))
    w.write(STRINGS + 0x700, rnd.choice((b"0\0", b"1\0", b"1\0")))
    w.write(STRINGS + 0x600, rnd.choice((b"\0", b"code_warning_fps\0", b"code_warning_fps\0")))
    for i in range(14):
        w.write(at(WARNINGS) + 16 * i, struct.pack("<iiQ", rnd.randrange(9999), rnd.getrandbits(31), rnd.choice((0, 0, 0x1234500))))
    w.write(at(COUNT), struct.pack("<i", rnd.randrange(15)))
    w.write(at(LOADED), struct.pack("<i", rnd.choice((0, 1, 1, 0x100))))
    w.write(at(CLOCK_SET), struct.pack("<i", rnd.randrange(2)))
    w.write(at(CLOCK_BASE), struct.pack("<i", rnd.randrange(5000)))
    w.u64(at(RGP) + 0x9CC8, 0x7777000)


def activity(w, rnd):
    begin(w, rnd)
    for address in (0x142D72DE0, 0x142D66F70):  # g_lobbyData's and g_partyData's inParty
        w.write(at(address) + 0xA094, struct.pack("<i", rnd.choice((0, 0, 1, 0x100))))
    noise = lambda used: rnd.getrandbits(32) & ~used
    flag = lambda *bits: sum(b for b in bits if rnd.random() < 0.3)
    w.write(at(0x143ED9A14), struct.pack("<I", noise(3) | flag(1, 2)))
    w.write(at(0x143ED8224), struct.pack("<I", rnd.choice((0, noise(0x6E))) | flag(2, 4, 8, 0x20, 0x40)))
    w.write(at(0x141EF91E0), struct.pack("<I", noise(1) | rnd.randrange(2)))


def clock(m, mu):
    """Each call is 7 ms later, so how often and when it is read shows."""
    record(b"time")
    state["clock"] = state.get("clock", 0x7FFFF000) + 7
    mu.reg_write(X.UC_X86_REG_RAX, state["clock"])


def number(m, mu):
    """atoi"""
    record(b"atoi", argument(mu, 0))
    mu.reg_write(X.UC_X86_REG_RAX, int(bytes(mu.mem_read(argument(mu, 0), 1))))


def lock(name):
    return lambda m, mu: record(name, argument(mu, 0), bytes(mu.mem_read(at(WARNINGS), 0xE4)))


IMPORTS = {"winmm.dll!timeGetTime": (clock, 0), "api-ms-win-crt-convert-l1-1-0.dll!atoi": (number, 1),
           "kernel32.dll!EnterCriticalSection": (lock(b"enter"), 1), "kernel32.dll!LeaveCriticalSection": (lock(b"leave"), 1)}
CASES = [
    one("Com_ErrorAbort", 12, message, lambda rnd: [], fakes={"Sys_Error": sys_error}),
    one("sub_1403B6FA0", 300, warnings, lambda rnd: [rnd.randrange(14), rnd.choice((0, 3000, 3000, -50)), ("q", STRINGS + 0x600)],
        fakes={"G_ExitAfterConnectPaths": called(b"exit", result=some(0, 0, 0, 0, 1)),
               "Material_RegisterHandle": called(b"load", *"siii", result=some(0, 0x55550000))}, imports=IMPORTS),
    one("sub_140430860", 400, activity, lambda rnd: [], "int"),
]
