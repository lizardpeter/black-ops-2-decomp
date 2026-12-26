"""Store bdTaskByteBuffer construction, header bounds and ownership."""
from harness import OBJECTS
from test_service_lifecycle import reg

BUFFER = OBJECTS + 0x50000
DATA = BUFFER + 0x200
PAYLOAD = DATA + 0x200
SIZES = [0, *range(1, 17), 127, 0xfffffffe]


def state(present=False, size=32, header=14):
    def write(writer):
        writer.write(BUFFER, b"\xa5" * 0x50)
        writer.u32(BUFFER + 0x10, size)
        writer.ptr(BUFFER + 0x18, DATA + 14)
        writer.ptr(BUFFER + 0x38, DATA if present else 0)
        writer.u32(BUFFER + 0x44, header)
        writer.write(PAYLOAD, bytes(range(128)))
    return write


def allocate(mu):
    # Exercise the failed allocation path without copying to the resulting cursor.
    return 0 if reg(mu, 0) == 256 + 14 + 4 else DATA


def case(name, ret, inputs, fakes=None, observe=None):
    return {"name": name, "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"], "ret": ret, "inputs": inputs,
            "fakes": fakes or {}, "observe": observe or {}}


def sample(args, **fields):
    return {"args": [BUFFER, *args], "setup": state(**fields)}


ALLOC = {"BdAllocate": allocate}
TRACE = {"BdAllocate": "q"}
HEADERS = (0, 1, 13, 14, 15, 0xffffffff)
CASES = [
    case("BdSetupTaskData", "void", [sample([n]) for n in SIZES + [256]], ALLOC, TRACE),
    case("BdConstructTaskByteBuffer", "ptr",
         [sample([n, typed]) for typed in (0, 1) for n in SIZES + [256]], ALLOC, TRACE),
    case("BdConstructTaskByteBufferFromData", "ptr",
         [sample([src, n, typed]) for src in (0, PAYLOAD) for n in (0, 1, 8, 127) for typed in (0, 1)], ALLOC, TRACE),
    case("BdDeleteTaskByteBuffer", "ptr",
         [sample([flags], present=p) for flags in range(8) for p in (False, True)],
         {"BdFree": lambda _: 0, "BdDestroyByteBuffer": lambda _: 0}, {"BdFree": "q", "BdDestroyByteBuffer": "q"}),
    case("BdAllocateTaskBuffer", "void",
         [sample([], present=p, size=n) for n in (0, 1, 8, 256) for p in (False, True)],
         {**ALLOC, "BdPlatformLog": lambda _: 0}, {**TRACE, "BdPlatformLog": "issssis"}),
    case("BdTaskBufferGetHeaderSize", "uint", [sample([], header=n) for n in HEADERS]),
    case("BdTaskBufferGetHeaderStart", "ptr",
         [sample([], header=n, present=p) for n in HEADERS if n <= 14 for p in (False, True)]),
    case("BdTaskBufferSetHeaderSize", "void", [sample([n]) for n in HEADERS]),
]
