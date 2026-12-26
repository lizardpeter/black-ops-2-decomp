"""Connection counters, reference ownership, queue reset and window operations."""
from harness import OBJECTS

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
SELF = OBJECTS + 0x66000
NODE = SELF + 0x200
ITEM = NODE + 0x200
TABLE = ITEM + 0x200
DESTROY = TABLE + 0x100
OUT = DESTROY + 0x100


def state(value=0):
    def write(w):
        for off in range(0, 64, 4):
            w.u32(SELF + off, value + off if value else 0)
    return write


def stats(low, high):
    def write(w):
        w.f32(SELF + 0x34, high)
        w.f32(SELF + 0x38, low)
        w.f32(SELF + 0x3c, -13.5)
    return write


def queue(offset, length, refs):
    def write(w):
        w.write(SELF, b"\xa5" * 64)
        w.ptr(TABLE, DESTROY)
        for i in range(4):
            item = ITEM + 32 * i
            w.ptr(item, TABLE)
            w.u32(item + 8, refs)
            node = NODE + 32 * i
            w.ptr(node, item if refs else 0)
            w.ptr(node + 8, node + 32 if i + 1 < length else 0)
            w.ptr(node + 16, node - 32 if i else 0)
        if offset is None:
            w.ptr(SELF + 24, ITEM if length else 0)
            w.ptr(SELF + 40, ITEM + 32 if refs else 0)
        else:
            w.ptr(SELF + offset, NODE if length else 0)
            w.ptr(SELF + offset + 8, NODE + 32 * (length - 1) if length else 0)
            w.u32(SELF + offset + 16, length)
            if offset == 8:
                w.ptr(SELF + 32, ITEM + 96 if refs else 0)
    return write


CASES = []


def add(name, ret, inputs, hooks=None):
    hooks = hooks or {}
    CASES.append({"name": "Bd" + name, "builds": STORES, "ret": ret, "inputs": inputs,
                  "fakes": {k: lambda _: 0 for k in hooks}, "observe": hooks})


def queues(offset, args):
    return [{"args": [SELF] + arg, "setup": queue(offset, n, refs)}
            for n in (0, 1, 3) for refs in (0, 1, 2) for arg in args]


for kind in ("ConnectionStatistics", "Packet", "UnreliableReceiveWindow", "UnreliableSendWindow"):
    add("Construct" + kind, "ptr", [{"args": [SELF], "setup": state(0xa5a5a5a5)}])

VALUES = (0, 1, 6, 1200, 0x80000000, 0xffffffff)
for direction in ("Sent", "Recv"):
    for counter in ("Bytes", "Packets", "PacketSize"):
        add("ConnectionStatisticsAdd" + counter + direction, "void",
            [{"args": [SELF, amount], "setup": state(start)}
             for amount in VALUES for start in (0, 10, 0xffffff00)])
add("ConnectionStatisticsSetLastRTT", "void",
    [{"args": [SELF, ("f", value)], "setup": stats(low, high)}
     for low, high in ((0, 0), (2, 8), (0, 4), (-1, 0))
     for value in (-1.0, 0.0, 1.25, 2.0, 10.5)])
add("ConstructPacketWithTag", "ptr",
    [{"args": [SELF, tag, capacity], "setup": state(0xabababab)} for tag in (0, 99) for capacity in VALUES])
add("ConstructSequenceNumber", "ptr", [[SELF, x] for x in VALUES])
add("PacketIsEmpty", "bool", queues(8, [[]]))
add("MessageHasPayload", "bool", queues(None, [[]]))
add("MessageHasUnencryptedPayload", "bool", queues(None, [[]]))
add("MessageGetUnencryptedPayload", "ptr", queues(None, [[OUT]]))
hooks = {"BdFree": "q", DESTROY: "qi"}
add("ClearReferenceList", "void", queues(0, [[]]), hooks)
add("UnreliableReceiveWindowGetNext", "ptr", queues(16, [[OUT]]), hooks)
for name, offset in (("Packet", 8), ("UnreliableSendWindow", 16), ("UnreliableReceiveWindow", 16)):
    add("Destroy" + name, "void", queues(offset, [[]]), hooks)
    add("Delete" + name, "ptr", queues(offset, [[i] for i in (0, 1, 4, 5)]), hooks)
    if offset == 16:
        add("Reset" + name, "void", queues(offset, [[]]), hooks)
add("DeleteMessage", "ptr", queues(None, [[i] for i in (0, 1, 4, 5)]),
    dict(hooks, BdDestroyReferencable="q"))
