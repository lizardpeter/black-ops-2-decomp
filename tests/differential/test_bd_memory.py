"""Demonware allocator callback dispatch, reference counting and string capacity reuse."""
import symbols
from harness import OBJECTS
from test_service_lifecycle import get32

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
LEFT = OBJECTS + 0x74000
RIGHT = LEFT + 8
HEAD = LEFT + 0x100
TEXT = HEAD + 24
OTHER = HEAD + 0x200
NEW = OTHER + 0x200
CALLBACK = NEW + 0x200
MODE = CALLBACK + 0x100
BREAKS = MODE + 4
CASES = []


def install(build, slot, mode):
    def write(w):
        w.ptr(symbols.resolve(build, slot)[0], CALLBACK if mode else 0)
        w.write(NEW, b"\xa5" * 256)
        w.u32(MODE, mode)
        w.u32(BREAKS, 0)
    return write


def callback(mu):
    return NEW if get32(mu, MODE) == 1 else 0


def debug_break(machine, mu):
    mu.mem_write(BREAKS, b"\x01\x00\x00\x00")
    return 0


def memory(name, slot, args, spec):
    return {"name": "Bd" + name, "builds": STORES, "ret": "void" if name == "Free" else "ptr",
            "fakes": {CALLBACK: callback}, "observe": {CALLBACK: spec},
            "imports": {"DebugBreak": (debug_break, 0)},
            "by_build": {b: {"inputs": [{"args": a, "setup": install(b, "Bd" + slot + "Func", mode)}
                                        for a in args for mode in range(3)]} for b in STORES}}


CASES.extend([
    memory("Allocate", "Allocate", [[0], [123], [("q", 0x100000002)]], "q"),
    memory("Reallocate", "Reallocate", [[0, 3], [HEAD, 0], [HEAD, 51]], "qq"),
    memory("Free", "Deallocate", [[0], [HEAD]], "q"),
    memory("Calloc", "Allocate", [[0, 0], [5, 11], [3, 64]], "q"),
])
for aligned in ("", "Aligned"):
    for op in ("Allocate", "Deallocate", "Reallocate"):
        CASES.append({"name": "BdSet" + aligned + op, "builds": STORES, "ret": "void",
                      "inputs": [[0], [CALLBACK]]})


def strings(length=9, refs=1, capacity=64, shared=False, zero=False):
    def write(w):
        w.ptr(LEFT, TEXT)
        w.ptr(RIGHT, TEXT if shared else OTHER + 24)
        w.u32(HEAD, refs)
        w.u64(HEAD + 8, 9)
        w.u64(HEAD + 16, capacity)
        w.write(TEXT, b"abcdefghi\0")
        w.u32(OTHER, 2)
        w.u64(OTHER + 8, length)
        w.u64(OTHER + 16, 256)
        w.write(OTHER + 24, (b"abc\0" if zero else b"") + (b"abcdefghijklmnopqrstuvwxyz" * 8)[:length] + b"\0")
        w.write(NEW, b"\xcd" * 256)
    return write


def string_case(name, ret, inputs):
    return {"name": "Bd" + name, "ret": ret, "builds": STORES, "inputs": inputs,
            "fakes": {"BdAllocate": lambda _: NEW, "BdFree": lambda _: 0},
            "observe": {"BdAllocate": "q", "BdFree": "q"}}


LENGTHS = (0, 1, 9, 62, 63, 64, 65, 127, 128)
CASES.extend([
    string_case("InitEmptyString", "ptr", [[LEFT]]),
    string_case("InitStringFromCString", "ptr",
                [{"args": [LEFT, OTHER + 24], "setup": strings(n)} for n in LENGTHS]),
    string_case("InitStringFromBytes", "ptr",
                [{"args": [LEFT, OTHER + 24, n], "setup": strings(n, zero=z)} for n in LENGTHS for z in (0, 1)]),
    string_case("StringAssign", "ptr",
                [{"args": [LEFT, RIGHT], "setup": strings(refs=refs, shared=s)}
                 for refs in (1, 2, 4) for s in (0, 1)]),
    string_case("StringAssignCString", "ptr",
                [{"args": [LEFT, OTHER + 24], "setup": strings(n, refs, cap)}
                 for n in LENGTHS for refs in (1, 2) for cap in (16, 64)]),
    string_case("StringLength", "uint64",
                [{"args": [RIGHT], "setup": strings(n, zero=True)} for n in LENGTHS]),
    string_case("StringEquals", "bool",
                [{"args": [LEFT, RIGHT], "setup": strings(n, shared=s)} for n in LENGTHS for s in (0, 1)]),
])
