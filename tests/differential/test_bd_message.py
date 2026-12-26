"""Message payload ownership and byte/bit buffer creation."""
from harness import OBJECTS
from test_service_lifecycle import get32

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
MESSAGE = OBJECTS + 0x71000
COUNT = MESSAGE + 0x80
FAIL = COUNT + 4
OUT = COUNT + 8
DATA = MESSAGE + 0x100
POOL = MESSAGE + 0x200


def setup(existing=False, checked=False, fail=False):
    def write(w):
        w.write(MESSAGE, b"\x55" * 64)
        w.ptr(MESSAGE + 24, DATA if existing else 0)
        w.u8(MESSAGE + 32, checked)
        w.u32(COUNT, 0)
        w.u32(FAIL, fail)
        w.write(DATA, bytes(range(64)))
        w.write(POOL, b"\xab" * 0x800)
    return write


def allocate(mu):
    i = get32(mu, COUNT)
    mu.mem_write(COUNT, (i + 1).to_bytes(4, "little"))
    return 0 if get32(mu, FAIL) else POOL + 256 * i


def case(name, inputs):
    return {"name": "Bd" + name, "ret": "ptr", "builds": STORES, "inputs": inputs,
            "fakes": {"BdAllocate": allocate, "BdFree": lambda _: 0},
            "observe": {"BdAllocate": "q", "BdFree": "q"}}


CASES = [
    case("ConstructByteBuffer",
         [{"args": [MESSAGE, size, checked], "setup": setup(fail=fail)}
          for size in (0, 1, 13) for checked in (0, 1) for fail in (0, 1)]),
    case("ConstructMessage",
         [{"args": [MESSAGE, 17, data, size, marker, extra, extra_size], "setup": setup()}
          for data in (0, DATA, DATA + 1) for size in (0, 1, 13) for marker in (0, 1)
          for extra, extra_size in ((0, 0), (DATA, 0), (0, 9), (DATA, 21))]),
    case("MessageGetPayload",
         [{"args": [MESSAGE, OUT], "setup": setup(existing, checked, fail)}
          for existing in (0, 1) for checked in (0, 1) for fail in (0, 1)]),
]
