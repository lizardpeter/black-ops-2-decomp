"""Sound update scheduling. Compare the lock and clock state, the worker and its input at submission."""
from unicorn import x86_const as X

import symbols

BUILDS = ("t6mp_msstore", "t6zm_msstore", "t6sp_msstore")
CLOCK_INIT = "t6s@win32/win_shared.cpp@Sys_Milliseconds@initialized"
FENCE = "t6s@sound/snd_public_async.cpp@@snd_update_fence"
START = "t6s@sound/snd_public_async.cpp@@snd_update_start"
STATE = {}


def va(name):
    return symbols.resolve(STATE["build"], name)[0]


def clock(m, mu):
    # The comparison and the start of a new update take separate samples.
    m.observed.append(("timeGetTime", STATE["now"]))
    mu.reg_write(X.UC_X86_REG_RAX, STATE["now"] & 0xFFFFFFFF)
    STATE["now"] += 3
    if STATE.pop("reset", False):
        m.program_write(va(CLOCK_INIT), bytes(4))


def submit(mu):
    data = mu.reg_read(X.UC_X86_REG_RDX)
    STATE["m"].observed.append(("submit", mu.reg_read(X.UC_X86_REG_RCX), bytes(mu.mem_read(data, 4)),
                                bytes(mu.mem_read(va(FENCE), 4)), bytes(mu.mem_read(va(START), 4))))


def setup(build, *, dedicated=False, silent=False, init=1, magic=0x23459876, fence=0,
          now=1116, base=1000, start=100, initialized=1, reset=False):
    def run(w):
        STATE.update(m=w.m, build=build, dedicated=dedicated, now=now, reset=reset)
        w.u8(va("win_noSound"), silent)
        w.u32(va("g_snd_init"), init)
        w.u32(va("g_snd_magic"), magic)
        w.u32(va(FENCE), fence)
        w.u32(va(START), start)
        w.u32(va("sys_timeBase"), base)
        w.u32(va(CLOCK_INIT), initialized)
    return run


def possibly_update(build):
    fakes = {"Store_UI_NotifyFlag": submit, "Com_Error": lambda mu: STATE["m"].end_call()}
    observe = {"Com_Error": "isi"}
    if build != "t6sp_msstore":
        fakes["Com_IsDedicatedServer"] = lambda mu: STATE["dedicated"]
        observe["Com_IsDedicatedServer"] = ""

    def case(minimum=15, **settings):
        return {"args": [minimum], "setup": setup(build, **settings)}

    inputs = [case(limit, now=1100 + elapsed) for limit in (-1, 0, 15, 0x7FFFFFFF)
              for elapsed in (-0x80000000, -1, 0, 1, 14, 15, 16, 0x7FFFFFFF)]
    inputs += [case(silent=True, magic=0), case(init=0, magic=0), case(magic=0xDEADBEEF),
               case(fence=1), case(fence=-1), case(now=10, base=0xFFFFFFF0, start=10),
               case(initialized=0, start=0), case(0, initialized=0, start=0), case(reset=True)]
    if build != "t6sp_msstore":
        inputs.append(case(dedicated=True, magic=0))
    return {"inputs": inputs, "fakes": fakes, "observe": observe}


CASES = [{"name": "SND_PossiblyUpdate", "ret": "void", "builds": BUILDS, "imports": {"winmm.dll!timeGetTime": (clock, 0)},
          "by_build": {b: possibly_update(b) for b in BUILDS}}]
