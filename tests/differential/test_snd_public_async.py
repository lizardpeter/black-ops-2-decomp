"""Sound update scheduling. Compare the lock and clock state, the worker and its input at submission."""
import struct

from unicorn import UC_HOOK_MEM_READ
from unicorn import x86_const as X

import symbols
from harness import OBJECTS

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


def stop(mu):
    STATE["m"].end_call()
    return 0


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
    fakes = {"Store_UI_NotifyFlag": submit, "Com_Error": stop}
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

CMD = OBJECTS + 0x8000
NEXT = CMD + 0xA0


def assist(mu):
    # Another update can claim the fence before this thread returns from helping the worker.
    if STATE["busy"] == 0:
        STATE["m"].program_write(va(FENCE), bytes(4))
    else:
        STATE["busy"] -= 1
        if STATE["corrupt"]:
            STATE["m"].program_write(va("g_snd_magic"), bytes(4))


def waits(build):
    def case(busy=0, corrupt=False, **settings):
        def run(w):
            setup(build, **settings)(w)
            STATE.update(busy=busy, corrupt=corrupt)
        return {"args": [], "setup": run}

    return {"inputs": [case(), case(initialized=0), case(init=0, magic=0), case(magic=0),
                       case(fence=1), case(2, fence=1), case(1, True, fence=1), case(fence=-1, silent=True)]}


def replenish(mu):
    STATE["empty"] -= 1
    if not STATE["empty"]:
        STATE["m"].program_write(va("g_snd_commandFreeList"), struct.pack("<Q", CMD))


def allocations(build):
    def case(empty=0, link=NEXT, count=1, race=False, **settings):
        def run(w):
            setup(build, **settings)(w)
            STATE.update(empty=empty)
            w.u32(va("g_snd_commandInUse"), count)
            w.u64(va("g_snd_commandFreeList"), 0 if empty else CMD)
            w.write(CMD, b"\xCC" * 0x140)
            w.u64(CMD, link)
            w.u64(NEXT, 0)
            if race:
                # Lose the first cmpxchg: a concurrent consumer took CMD while we were reading CMD->next.
                def take(mu, access, address, size, value, data):
                    mu.hook_del(hook)
                    w.m.program_write(va("g_snd_commandFreeList"), struct.pack("<Q", NEXT))
                hook = w.m.mu.hook_add(UC_HOOK_MEM_READ, take, begin=CMD, end=CMD)
        return {"args": [], "setup": run}

    return {"inputs": [case(), case(link=0), case(count=0xFFFFFFFF), case(init=0, magic=0),
                       case(magic=0), case(empty=1), case(empty=3), case(race=True)]}


def peeks(build):
    def case(head, tail, ptr):
        def run(w):
            STATE.update(build=build)
            queue = va("store_sndCommandQueue")
            w.u64(queue + 8 * tail, ptr)
            w.write(queue + 0x2000, struct.pack("<II", head, tail))
        return {"args": [], "setup": run}

    return {"inputs": [case(h, t, p) for h in (0, 1, 1023) for t in (0, 1, 1023) for p in (0, CMD)]}


def shutdowns(build):
    def case(init, ptr):
        def run(w):
            setup(build, init=init)(w)
            STATE["cmd"] = ptr
            w.write(CMD, b"\xCC" * 0xA0)
        return {"args": [], "setup": run}

    return {"inputs": [case(init, ptr) for init in (0, 1, -1) for ptr in (0, CMD)]}


CASES += [
    {"name": "SND_UpdateWait", "ret": "void", "builds": BUILDS, "imports": {"winmm.dll!timeGetTime": (clock, 0)},
     "fakes": {"Com_Error": stop, "Store_UI_NotifyFlag": submit,
               "Sys_AssistAndWaitWorkerCmdInternal": assist, "jqFlush": lambda mu: None},
     "observe": {"Com_Error": "isi", "Sys_AssistAndWaitWorkerCmdInternal": "q", "jqFlush": "qq"},
     "by_build": {b: waits(b) for b in BUILDS}},
    {"name": "SND_GetNewCommand", "ret": "ptr", "builds": BUILDS, "fakes": {"SND_UpdateWait": replenish, "Com_Error": stop},
     "observe": {"SND_UpdateWait": "", "Com_Error": "isi"}, "by_build": {b: allocations(b) for b in BUILDS}},
    {"name": "SND_CommandPeek", "ret": "ptr", "builds": BUILDS, "by_build": {b: peeks(b) for b in BUILDS}},
    {"name": "SND_Shutdown", "ret": "void", "builds": BUILDS,
     "fakes": {"SND_NotifyPump": lambda mu: None, "SND_GetNewCommand": lambda mu: STATE["cmd"],
               "SND_CommandPush": lambda mu: None, "SND_UpdateWait": lambda mu: None},
     "observe": {"SND_NotifyPump": "", "SND_GetNewCommand": "", "SND_CommandPush": "q", "SND_UpdateWait": ""},
     "by_build": {b: shutdowns(b) for b in BUILDS}},
]
