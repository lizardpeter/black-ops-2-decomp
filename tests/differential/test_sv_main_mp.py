"""server_mp/sv_main_mp.cpp (Store MP and ZM): SV_RunEventLoop.

The Windows calls are modelled and logged in order (WaitForSingleObject, ResetEvent and SetEvent with their handles,
GetCurrentThreadId), QueryPerformanceCounter steps a counter by a case's amount, and Com_ServerPacketEvent is faked
and its calls compared. The inputs cover sv.allowNetPackets either way, the thread id cached or not, the two event
handles, and gEventLoopTicks with a carry into its high word.
"""
import random
import struct

from unicorn import x86_const as x86

import symbols
from harness import OBJECTS, TLS_BLOCK

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
LOG = OBJECTS + 0x1F0000
THREAD_ID_TLS = 0x3C  # g_currentThreadId's offset in the TLS block (both builds)
S = {}
rng = random.Random(0x1403D8010)


def va(build, name):
    hit = symbols.resolve(build, name)
    assert hit, f"{name} not identified in {build}"
    return hit[0]


def arg(mu, i):
    return mu.reg_read((x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8, x86.UC_X86_REG_R9)[i])


def result(mu, v):
    mu.reg_write(x86.UC_X86_REG_RAX, v & 0xFFFFFFFFFFFFFFFF)


def log(m, tag, value):
    n = struct.unpack("<I", bytes(m.mu.mem_read(LOG, 4)))[0]
    m.program_write(LOG + 8 + 16 * n, struct.pack("<QQ", tag, value & 0xFFFFFFFFFFFFFFFF))
    m.program_write(LOG, struct.pack("<I", n + 1))


def qpc(m, mu):
    S["counter"] += S["step"]
    m.program_write(arg(mu, 0), struct.pack("<q", S["counter"]))
    result(mu, 1)


def wait(m, mu):
    log(m, 0x7A17, arg(mu, 0) ^ (arg(mu, 1) << 40))
    result(mu, 0)


def thread_id(m, mu):
    log(m, 0x71D, 0)
    result(mu, 0x2468)


def reset(m, mu):
    log(m, 0x5E7, arg(mu, 0))
    result(mu, 1)


def set_(m, mu):
    log(m, 0x5E7 + 1, arg(mu, 0))
    result(mu, 1)


IMPORTS = {"kernel32.dll!QueryPerformanceCounter": (qpc, 1), "kernel32.dll!WaitForSingleObject": (wait, 2),
           "kernel32.dll!GetCurrentThreadId": (thread_id, 0), "kernel32.dll!ResetEvent": (reset, 1),
           "kernel32.dll!SetEvent": (set_, 1)}


def setup(build, p):
    def run(w):
        S.clear()
        S.update(counter=p["counter"], step=p["step"])
        w.write(va(build, "sv") + 0x11, struct.pack("<B", p["allow"]))
        w.write(va(build, "t6s@qcommon/threads.cpp@@allowServerNetworkEvent"), struct.pack("<Q", p["allowEvent"]))
        w.write(va(build, "t6s@qcommon/threads.cpp@@serverNetworkCompletedEvent"), struct.pack("<Q", p["doneEvent"]))
        w.write(TLS_BLOCK + THREAD_ID_TLS, struct.pack("<I", p["threadId"]))
        w.write(va(build, "gEventLoopTicks"), struct.pack("<Q", p["ticks"]))
    return run


def params():
    out = []
    for _ in range(40):
        out.append({"allow": rng.randrange(2), "threadId": rng.choice([0, 0, 0x1357]),
                    "allowEvent": rng.choice([0x1C4, 0x7FF00001234]), "doneEvent": rng.choice([0x2B8, 0x7FF00009876]),
                    "counter": rng.choice([0, 10 ** 9, (1 << 32) - 5]), "step": rng.choice([1, 300, 1 << 31]),
                    "ticks": rng.choice([0, 0xFFFFFFF0, 1 << 40])})
    return out


FAKES = {"Com_ServerPacketEvent": lambda mu: None}
OBSERVE = {"Com_ServerPacketEvent": ""}

CASES = [{"name": "SV_RunEventLoop", "ret": "void", "builds": BUILDS, "imports": IMPORTS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": [{"args": [], "setup": setup(b, p)} for p in params()]}
                       for b in BUILDS}}]
