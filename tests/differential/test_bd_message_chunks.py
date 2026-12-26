"""bdDataChunk message ownership and bdSAckChunk gap list updates."""
from harness import OBJECTS

SELF = OBJECTS + 0x85000
FIRST = SELF + 0x100
SECOND = FIRST + 0x100
NEW = SECOND + 0x100
BLOCK = NEW + 0x100
MESSAGE = BLOCK + 0x100
TABLE = MESSAGE + 0x100
DELETE = TABLE + 0x100
CASES = []


def state(count, ack):
    def write(w):
        w.write(SELF, b"\xa5" * 64)
        w.ptr(BLOCK, 0xfedcba9876543210)
        w.write(NEW, b"\x5a" * 24)
        if ack:
            w.ptr(SELF + 32, FIRST if count else 0)
            w.ptr(SELF + 40, (SECOND if count == 2 else FIRST) if count else 0)
            w.u32(SELF + 48, count)
            w.ptr(FIRST + 8, SECOND if count >= 2 else 0)
            w.ptr(SECOND + 16, FIRST)
            w.ptr(SECOND + 8, 0)
        else:
            w.ptr(SELF + 24, MESSAGE if count else 0)
            w.u8(SELF + 32, count)
            w.write(SELF + 34, (count * 19331).to_bytes(2, "little"))
            w.ptr(MESSAGE, TABLE)
            w.u32(MESSAGE + 8, count)
            w.ptr(TABLE, DELETE)
    return write


def add(name, ret, args=None):
    start = SELF + 32 if name == "SAckAppendGap" else SELF
    CASES.append({"name": "Bd" + name, "ret": ret,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": [start] + a, "setup": state(count, "SAck" in name)}
                             for count in range(4) for a in (args or [[]])],
                  "fakes": {"BdAllocate": lambda _: NEW, "BdFree": lambda _: 0, DELETE: lambda _: 0},
                  "observe": {"BdAllocate": "q", "BdFree": "q", DELETE: "qi"}})


for kind in ("DataChunk", "SAckChunk"):
    add("Construct" + kind, "ptr")
    add("Delete" + kind, "ptr", [[f] for f in (0, 1, 4, 5)])
add("DataChunkGetFlags", "uchar")
add("DataChunkGetSequenceNumber", "ushort")
add("DataChunkGetMessage", "ptr", [[BLOCK]])
add("SAckGetWindowCredit", "uint64")
for method in ("DataChunkSetSequenceNumber", "SAckSetCumulativeAck", "SAckSetWindowCredit"):
    add(method, "void", [[n] for n in (0, 1, 65535, 0x123456789abcdef0)])
for method in ("SAckChunkAddGap", "SAckAppendGap"):
    add(method, "void", [[BLOCK]])
