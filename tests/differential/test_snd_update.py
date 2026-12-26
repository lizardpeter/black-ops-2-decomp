"""Store sound worker: eight at a time, reverse free list, frame counters and fence release."""
import struct

from unicorn import UC_HOOK_MEM_WRITE
from unicorn import x86_const as X

import symbols
from harness import OBJECTS

BUILDS = ("t6mp_msstore", "t6zm_msstore", "t6sp_msstore")
FENCE = "t6s@sound/snd_public_async.cpp@@snd_update_fence"
BATCH, WORKER, INPUT, NODES = (OBJECTS + n for n in (0x40, 0x200, 0x300, 0x1000))
STATE = {}


def address(name):
    return symbols.resolve(STATE["build"], name)[0]


def counter(m, mu):
    m.observed.append(("counter",))
    m.program_write(mu.reg_read(X.UC_X86_REG_RCX), struct.pack("<Q", STATE["ticks"].pop(0)))
    mu.reg_write(X.UC_X86_REG_RAX, 1)


def process(mu):
    m = STATE["m"]
    # At dispatch, the entire group has already been removed. A handler can stop later commands in the group.
    queue = STATE["queue"]
    m.observed.append(("dispatch", bytes(mu.mem_read(queue + 0x2004, 4))))
    if STATE["stop"]:
        m.program_write(address("g_snd_command_process_flag"), bytes(1))


def update(mu):
    STATE["m"].observed.append(("update", *(bytes(mu.mem_read(address(name), 4))
                                            for name in ("g_snd_frameCommandCount", "g_snd_commandPumpUsec", FENCE))))


def free_data(mu):
    STATE["m"].observed.append(("free", bytes(mu.mem_read(address(FENCE), 4))))


def inputs(build):
    def case(n, tail=1020, enabled=True, init=1, size=4, hole=-1, stop=False, backwards=False, race=False):
        def setup(w):
            STATE.update(m=w.m, build=build, ticks=[200, 213, 198 if backwards else 399, 190 if backwards else 593],
                         stop=stop)
            w.u64(BATCH + 0x34, WORKER)
            w.u64(BATCH + 8, INPUT)
            w.u32(WORKER + 8, size)
            w.u32(address(FENCE), 1)
            w.u32(address("g_snd_init"), init)
            w.u8(address("g_snd_command_process_flag"), enabled)
            w.u32(address("g_snd_frameCommandCount"), 0xFFFFFFFF)
            w.u32(address("g_snd_commandPumpUsec"), 0xFFFFFFFF)
            w.u32(address("g_snd_frameUsec"), 0xFFFFFFFF)
            w.u32(address("g_snd_commandInUse"), n)
            head = address("g_snd_commandFreeList")
            w.u64(head, NODES + 0x30000)
            queue = STATE["queue"] = address("store_sndCommandQueue")
            w.write(queue + 0x2000, struct.pack("<II", (tail + n) % 1024, tail))
            if build != "t6sp_msstore":
                w.write(address("msecPerRawTimerTick"), struct.pack("<d", 0.0001))
            for i in range(n):
                cmd = NODES + 0xA0 * i
                w.u64(queue + 8 * ((tail + i) % 1024), 0 if i == hole else cmd)
                w.u32(cmd + 8, i % 48 + 1)
            if race:
                # A producer takes the old free-list head just before the batch is returned.
                def take(mu, access, address, size, value, data):
                    if value:
                        mu.hook_del(hook)
                        w.m.program_write(head, bytes(8))
                hook = w.m.mu.hook_add(UC_HOOK_MEM_WRITE, take, begin=NODES, end=NODES)
        return {"args": [BATCH], "setup": setup}

    return [case(n, enabled=e, init=i, size=size) for n in (0, 1, 7, 8, 9, 16, 31)
            for e in (True, False) for i in (0, 1) for size in (4, 0xD0, 0xD1)] + [
                case(14, stop=True), case(12, hole=4), case(1, backwards=True), case(12, race=True), case(1023, tail=0)]


CASES = [{"name": "updatesound_workerCallback", "ret": "int", "builds": BUILDS,
          "imports": {"kernel32.dll!QueryPerformanceCounter": (counter, 1)},
          "fakes": {"SND_CommandProcess": process, "SNDL_Update": update, "jqFreeBatchData": free_data},
          "observe": {"SND_CommandProcess": "q", "jqFreeBatchData": "q"},
          "by_build": {b: {"inputs": inputs(b)} for b in BUILDS}}]
