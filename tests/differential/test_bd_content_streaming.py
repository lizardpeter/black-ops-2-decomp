"""bdContentStreamingBase state transitions and overall task ownership."""
from harness import OBJECTS

SELF = OBJECTS + 0x80000
TABLE = SELF + 0x2200
OLD = TABLE + 0x100
REMOTE = OLD + 0x100
NEW = REMOTE + 0x100
OUT = NEW + 0x100
DELETE = OUT + 16
FINALIZE = DELETE + 16
RESET = FINALIZE + 16
CASES = []


def setup(state, refs, finalize):
    def write(w):
        w.u32(SELF + 12, state)
        w.ptr(SELF + 0x2008, OLD if refs else 0)
        w.ptr(SELF + 0x2010, REMOTE)
        w.ptr(SELF + 0x2018, TABLE)
        w.u8(SELF + 0x2055, finalize)
        w.ptr(OLD, TABLE)
        w.u32(OLD + 8, refs)
        w.u32(OLD + 0x50, 7)
        w.u32(REMOTE + 0x50, 22)
        w.ptr(TABLE, DELETE)
        w.ptr(TABLE + 48, FINALIZE)
        w.ptr(TABLE + 104, RESET)
        w.write(NEW, b"\x5a" * 96)
    return write


def add(name, ret, inputs):
    hooks = {"BdPlatformLog": ("issssit", lambda _: 0), "BdAllocate": ("q", lambda _: NEW),
             DELETE: ("qi", lambda _: 0), FINALIZE: ("q", lambda _: 0), RESET: ("q", lambda _: 0)}
    CASES.append({"name": "BdContent" + name, "ret": ret, "inputs": inputs,
                  "builds": ["t6mp_msstore", "t6zm_msstore"],
                  "fakes": {k: v[1] for k, v in hooks.items()},
                  "observe": {k: v[0] for k, v in hooks.items()}})


add("SetState", "void", [{"args": [SELF, new, code], "setup": setup(old, 1, finalize)}
                         for old in range(6) for new in range(6) for code in (0, 31) for finalize in (0, 1)])
for op in ("Start", "StartUpload", "StartDownload", "StartDelete", "StartCopy"):
    add(op, "ptr", [{"args": [SELF, OUT] + ([0x10065] if op == "Start" else []),
                     "setup": setup(state, refs, 1)} for refs in (0, 1, 2) for state in range(6)])

READY = RESET + 16
ABORT = READY + 16
FINISHED = ABORT + 16
RESULT = FINISHED + 16


def transfer(state, refs, available, active):
    def write(w):
        setup(state, refs, 0)(w)
        w.u32(SELF + 8, active)
        w.u32(SELF + 0x10a4, 0xa5a5a5a5)
        w.ptr(SELF + 0x2010, REMOTE if active else 0)
        w.ptr(TABLE + 40, READY)
        w.ptr(TABLE + 72, ABORT)
        w.ptr(TABLE + 80, FINISHED)
        w.u8(RESULT, available)
    return write


def available(mu):
    return mu.mem_read(RESULT, 1)[0]


for op, args in (("InitDelete", [[]]), ("InitDownload", [[OUT, 65536, OLD, NEW, 311, 599]]),
                 ("AbortHTTP", [[0], [1]])):
    add(op, "void" if op == "AbortHTTP" else "bool",
        [{"args": [SELF] + a, "setup": transfer(s, r, ok, active)}
         for a in args for s in (0, 2, 3) for r in (0, 1) for ok in (0, 1) for active in (0, 1)])
    CASES[-1]["fakes"].update({READY: available, FINISHED: available, ABORT: lambda _: 0})
    CASES[-1]["observe"].update({READY: "q", FINISHED: "q", ABORT: "q"})
