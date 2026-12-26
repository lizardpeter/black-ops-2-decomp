"""QoS packet layouts, cursor rollback, payload ownership and serialized sizes."""
import struct

from harness import OBJECTS
from test_service_lifecycle import get32

SELF = OBJECTS + 0x81000
DATA = SELF + 0x100
NEW = DATA + 0x800
OLD = NEW + 0x800
NEXT = OLD + 0x100
OK = NEXT + 8
CASES = []


def state(length, success, offset=0):
    def write(w):
        w.write(SELF, b"\xa5" * 40)
        w.ptr(SELF + 8, 1234567)
        w.u8(SELF + 16, success)
        w.ptr(SELF + 24, OLD if length else 0)
        w.u32(SELF + 32, length)
        w.u32(OK, success)
        w.write(OLD, b"payload")
        w.write(DATA, bytes(range(256)) * 6)
        w.write(DATA + offset, struct.pack("<BIQBI", 41, 123, 123456, 1, length))
        w.u32(NEXT, 0xaabbccdd)
    return write


def add(name, ret, args, buffers=False):
    hooks = {"BdFree": ("q", lambda _: 0), "BdAllocate": ("q", lambda mu: NEW if get32(mu, OK) else 0),
             "BdPlatformLog": ("issssit", lambda _: 0), "BdClockMicroseconds": ("", lambda _: 3000000)}
    inputs = [{"args": [SELF] + a, "setup": state(n, ok, a[2] if buffers else 0)}
              for a in args for n in (0, 7) for ok in (0, 1)]
    CASES.append({"name": "BdQoS" + name, "ret": ret, "inputs": inputs,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "fakes": {k: v[1] for k, v in hooks.items()},
                  "observe": {k: v[0] for k, v in hooks.items()}})


for packet in ("Request", "Reply"):
    add("Construct" + packet, "ptr", [[]])
    for operation in ("Serialize", "Deserialize"):
        add(packet + operation, "bool",
            [[DATA, n, offset, NEXT] for offset in (0, 3) for n in range(offset, offset + 27)], True)
add("ConstructTimedRequest", "ptr", [[1, 2], [0xffffffff, 0]])
add("DestroyReply", "void", [[]])
for method, result in (("RequestGetSecId", "uint"), ("RequestGetTimestamp", "uint64"), ("ReplyGetData", "ptr"),
                       ("ReplyGetEnabled", "bool"), ("ReplyGetId", "uint"), ("ReplyGetElapsedTime", "float"),
                       ("ReplyGetSerializedSize", "uint")):
    add(method, result, [[]])
add("ReplySetData", "bool", [[DATA, n] for n in (0, 1, 1269, 1270, 1271, 1288)])
add("ReplySetEnabled", "void", [[0], [1]])
add("ReplySetId", "void", [[0], [0x12345678]])
