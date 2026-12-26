"""Bit buffer cursors, partial bytes, reallocations and data type markers."""
from harness import OBJECTS
from test_service_lifecycle import get32

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
SELF = OBJECTS + 0x6c000
DATA = SELF + 0x100
OUT = DATA + 0x100
NEW = OUT + 0x100
ALLOCATIONS = NEW + 0x400
CASES = []


def setup(pos=1, size=5, capacity=8, checked=True, limit=40):
    def write(w):
        w.write(SELF, b"\xa5" * 0x30)
        w.ptr(SELF + 16, DATA if capacity else 0)
        w.u32(SELF + 24, capacity)
        w.u32(SELF + 28, size)
        w.u32(SELF + 32, pos)
        w.u32(SELF + 36, limit)
        w.u32(SELF + 40, pos)
        w.u8(SELF + 44, 0)
        w.u8(SELF + 45, checked)
        w.write(DATA, bytes(range(0x5b, 0x7b)))
        w.write(OUT, bytes(range(0xe0, 0x100)))
        w.write(NEW, b"\x99" * 0x200)
        w.u32(ALLOCATIONS, 0)
    return write


def allocate(mu):
    n = get32(mu, ALLOCATIONS)
    mu.mem_write(ALLOCATIONS, (n + 1).to_bytes(4, "little"))
    return NEW + n * 0x100


def add(name, ret, inputs, alloc=False, destroy=False):
    hooks = {"BdAllocate": allocate, "BdFree": lambda _: 0} if alloc else {}
    if destroy:
        hooks.update({"BdDestroyReferencable": lambda _: 0, "BdFree": lambda _: 0})
    CASES.append({"name": "Bd" + name, "builds": STORES, "ret": ret, "inputs": inputs,
                  "fakes": hooks, "observe": {k: "q" for k in hooks}})


BITS = (0, 1, 3, 7, 8, 9, 15, 16, 31, 32, 39, 40, 41, 65)
add("HighBitNumber", "uint", [[x] for i in range(32) for x in (1 << i, (1 << i) - 1, (1 << i) + 1)])
add("ConstructBitBuffer", "ptr", [{"args": [SELF, n, check], "setup": setup()}
                                 for n in BITS for check in (0, 1)], alloc=True)
add("ConstructBitBufferFromData", "ptr", [{"args": [SELF, OUT + odd, n, marker], "setup": setup()}
                                         for n in BITS for marker in (0, 1) for odd in (0, 1)], alloc=True)
add("DeleteBitBuffer", "ptr", [{"args": [SELF, f], "setup": setup(capacity=capacity)}
                               for f in range(8) for capacity in (0, 8)], destroy=True)
add("BitArrayReserve", "void", [{"args": [SELF + 16, n], "setup": setup(size=used, capacity=capacity)}
                                for used, capacity in ((0, 0), (0, 5), (3, 5)) for n in (0, 1, 5, 6, 10, 11, 31)],
    alloc=True)
add("BitBufferReadBits", "bool", [{"args": [SELF, OUT, n], "setup": setup(pos, size)}
                                  for n in BITS for pos in range(12) for size in (2, 5)])
add("BitBufferWriteBits", "void", [{"args": [SELF, OUT, n], "setup": setup(pos)}
                                   for n in BITS for pos in (1, 2, 3, 4, 5, 6, 7, 8, 31, 39, 40)], alloc=True)
add("BitBufferGetTypeCheck", "bool", [{"args": [SELF], "setup": setup(checked=x)} for x in (0, 1)])
add("BitBufferSetTypeCheck", "void", [{"args": [SELF, x], "setup": setup(checked=1-x)} for x in (0, 1)])
add("BitBufferWriteDataType", "void", [{"args": [SELF, x], "setup": setup(pos, checked=active)}
                                       for active in (0, 1) for pos in (1, 6, 39)
                                       for x in (0, 13, 30, 31, 32, 0xffffffff)], alloc=True)
