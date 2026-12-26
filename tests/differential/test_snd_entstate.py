"""Entity cache, position copies and one notification per active entity per frame."""
import struct

from unicorn import x86_const as X

import symbols
from harness import OBJECTS

BUILDS = ("t6mp_msstore", "t6zm_msstore", "t6sp_msstore")
STATE = {}
NOTIFY = OBJECTS + 0x8000
HANDLE = (17 << 12) | 41


def va(name):
    return symbols.resolve(STATE["build"], "g_snd_" + name)[0]


def notify(mu):
    if not STATE["notify"]:
        return 0
    STATE["notify"] += 1
    return NOTIFY + 0x28 * (STATE["notify"] - 2)


def error(mu):
    STATE["m"].end_call()
    return 0


def timer(m, mu):
    tick = STATE["time"].pop(0)
    m.program_write(mu.reg_read(X.UC_X86_REG_RCX), struct.pack("<Q", tick))
    mu.reg_write(X.UC_X86_REG_RAX, 1)


def slot(w, i, handle, last, position, link):
    addr = STATE["states"] + 0x50 * i
    w.write(addr, struct.pack("<I15fIIQ", handle, *(i + k + 0.25 for k in range(15)), last, position, link))
    return addr


def prepare(w, build, give):
    STATE.update(build=build, m=w.m, notify=int(give))
    STATE.update(states=va("entState"), index=va("entStateIndex"))
    w.u32(va("frame"), 50)


def inputs(build, action):
    def case(handle=HANDLE, depth=1, hit=True, position=True, create=True, give=True, full=False):
        def run(w):
            prepare(w, build, give)
            link = 0
            for i in reversed(range(depth)):
                value = handle if hit and i == depth - 1 else (handle & 0xFFF) | ((100 + i) << 12)
                link = slot(w, i, value, 42, position, link)
            if (handle & 0xFFF) <= 0x700:
                w.u64(STATE["index"] + 8 * (handle & 0xFFF), link)
            if full:
                for i in range(depth, 272):
                    w.u32(STATE["states"] + i * 0x50 + 0x40, 4)
            else:
                slot(w, depth, 0xFFFFFF, 0, 1, NOTIFY)

        args = [handle, create] if action == "find" else [handle, bytes(range(12)), bytes(range(12, 24)), bytes(range(36))]
        return {"args": args, "setup": run}

    limit = 0x600 if build == "t6sp_msstore" else 0x700
    return ([case(handle=h) for h in (0, 0xFFE, 0xFFF, 0x80003, limit, limit + 1)] +
            [case(depth=n, hit=hit, create=create) for n in (0, 1, 2, 100, 101, 102)
             for hit in (True, False) for create in (True, False)] +
            [case(position=False), case(give=False, position=False), case(depth=0, full=True)])


def frames(build):
    def case(handles, ages, give=True, backwards=False, orphan=False):
        def run(w):
            prepare(w, build, give)
            STATE["time"] = [101, 100 if backwards else 1234]
            w.write(symbols.resolve(build, "msecPerRawTimerTick")[0], struct.pack("<d", 0.0001))
            w.u32(va("entStateUsec"), 0xFFFFFFFF)
            voices, hashes = va("voice"), va("voiceAliasHash")
            for i, handle in enumerate(handles):
                w.u32(hashes + i * 4, i + 1)
                w.u32(voices + i * 0x1E8 + 0x14, handle)
            link = 0
            for i in reversed(range(len(ages))):
                link = slot(w, i, HANDLE + (i << 12), (50 - ages[i]) & 0xFFFFFFFF, 1, link)
            w.u64(STATE["index"] + 8 * (HANDLE & 0xFFF), link)
            if orphan:
                slot(w, 271, HANDLE + 0x1000, 2, 1, 0)
        return {"args": [], "setup": run}

    return [case([], []), case([], [1], orphan=True), case([], [], orphan=True), case([], [0, 2, 3, 8, 50, -1]), case([HANDLE], []), case([HANDLE + (4 << 12)], [0, 1]), case([HANDLE], [0]),
            case([HANDLE] * 68, [3]), case([HANDLE], [3], False), case([0xFFF, 0xFFE, 0x80003], [5]),
            case([0x701], []), case([HANDLE + (1 << 12)], [4, 12]), case([HANDLE + (101 << 12)], [1] * 100 + [4]),
            case([], [1] * 100 + [4]), case([], [5, 4, 1], backwards=True)]


FAKES = {"Com_Error": error, "SND_GetNewNotify": notify, "SND_NotifyPush": lambda mu: None}
OBSERVE = {"Com_Error": "is", "SND_GetNewNotify": "", "SND_NotifyPush": "q"}
CASES = [{"name": name, "ret": ret, "builds": BUILDS, "fakes": FAKES, "observe": OBSERVE,
          "by_build": {b: {"inputs": inputs(b, action)} for b in BUILDS}}
         for name, ret, action in (("SND_FindEntState", "ptr", "find"), ("SNDL_SetEntState", "void", "set"),
                                   ("SND_GetEntPosition", "bool", "get"))]
CASES.append({"name": "SND_EntStateFrame", "ret": "void", "builds": BUILDS[:2], "fakes": FAKES, "observe": OBSERVE,
              "imports": {"kernel32.dll!QueryPerformanceCounter": (timer, 1)},
              "by_build": {b: {"inputs": frames(b)} for b in BUILDS[:2]}})


def loops(build):
    def case(mode, paused=False, now=17):
        def run(w):
            prepare(w, build, True)
            STATE["time"] = [110, 310]
            w.write(symbols.resolve(build, "msecPerRawTimerTick")[0], struct.pack("<d", 0.0001))
            w.u32(va("paused"), paused)
            w.u32(va("looptime"), now)
            voices, hashes = va("voice"), va("voiceAliasHash")
            for i in range(9):
                number = (-1, 200, 100 + i, 167)[mode]
                w.u32(va("pfutzLoops") + 4 * i if i < 8 else va("gfutzLoopId"), number)
            for i in range(68):
                v = voices + 0x1E8 * i
                alias = OBJECTS + 0x10000 + 0x80 * i
                w.u32(hashes + 4 * i, 0 if i == 31 else i + 1)
                w.u32(v + 0x14, 0xFFE if i == 32 else 9)
                w.u32(v + 0x2C, now if i == 33 else now - 1)
                w.u32(v + 0x40, 100 + i)
                w.u64(v + 0x88, alias)
                goal = {34: 0.0, 35: -0.0, 36: float("nan"), 37: -1.0}.get(i, 1.0)
                w.write(v + 0x11C, struct.pack("<fff", 0.75, goal, 2.0))
                w.u8(v + 0x1E5, i % 7 == 0)
                w.u32(alias + 0x30, 2 if i == 38 else 3)
                w.write(alias + 0x6A, struct.pack("<h", (0, 1, 2000, -1, 32767)[i % 5]))
        return {"args": [], "setup": run}

    return [case(mode) for mode in range(4)] + [case(2, True), case(2, now=0x7FFFFFFF)]


CASES.append({"name": "SNDL_UpdateLoopingSounds", "ret": "void", "builds": BUILDS,
              "imports": {"kernel32.dll!QueryPerformanceCounter": (timer, 1)},
              "fakes": {"SNDL_UpdateStaticSounds": lambda mu: None, "SND_StopVoice": lambda mu: None},
              "observe": {"SNDL_UpdateStaticSounds": "", "SND_StopVoice": "i"},
              "by_build": {b: {"inputs": loops(b)} for b in BUILDS}})
