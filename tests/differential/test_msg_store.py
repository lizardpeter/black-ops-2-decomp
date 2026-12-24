"""qcommon/msg.cpp and sv_msg_write.cpp, Store build: reading the message's plain values, and the clients' and actors'
deltas around the field readers and writers.

A message is 0x38 bytes over two buffers: its data, and the split data after it. The numbers' byte order functions are
the exe's no-swap ones, here made to swap, so what they are given and what is done with their result both show.
"""
import functools
import random
import struct

from auto import POOL, auto
from harness import OBJECTS, STACK, STACK_SIZE
from store_globals import at
from unicorn import x86_const as X

auto = functools.partial(auto, builds=["t6mp_msstore"])  # the other builds' callees have no names yet
MSG = OBJECTS + 0x80000
DATA, SPLIT, OUT, STATE = MSG + 0x1000, MSG + 0x2000, MSG + 0x3000, MSG + 0x4000


def message(w, size, split, readcount, bit=0, overflowed=0, maxsize=None, data=None, seed=0):
    rnd = random.Random(seed)
    w.write(DATA, (data or rnd.randbytes(0x100)) + b"\xEE" * 0x40)
    w.write(SPLIT, rnd.randbytes(0x100))
    w.write(MSG, struct.pack("<iiQQiiiiiiii", overflowed, 0, DATA, SPLIT, size if maxsize is None else maxsize, size, split,
                             readcount, bit, 5, 0, 0))
    for pointer, function in ((0x1441C4FA8, 0x140471A70), (0x1441C4FA0, 0x140471A80), (0x1441B2F38, 0x1400DEAB0)):
        w.u64(at(pointer), at(function))


def swap(bits):
    def run(mu):
        value = mu.reg_read(X.UC_X86_REG_RCX) & (1 << bits) - 1
        return int.from_bytes(value.to_bytes(bits // 8, "little"), "big")
    return run


SWAP = {"ShortNoSwap": swap(16), "LongNoSwap": swap(32), "Long64NoSwap": swap(64)}


def readers():
    """Every way a value can lie across the data's end, the split's, and past both."""
    out = []
    for size in (0, 1, 3, 8, 12):
        for split in (0, 1, 4, 9):
            for readcount in range(size + split + 2):
                out.append(lambda w, a=(size, split, readcount), n=len(out): message(w, *a, seed=n))
    return out


def bits():
    out = []
    for size, split in ((0, 0), (2, 0), (0, 2), (1, 1), (3, 2)):
        for bit in range(8 * (size + split) + 1):
            for more in (0, 1):
                a = (size, split, (bit + 7) // 8 + more, bit)
                out.append(lambda w, a=a, n=len(out): message(w, *a, seed=n))
    return out


def case(name, setups, args=(), ret="int", fakes=None, observe=None):
    inputs = [{"args": [("q", MSG), *(a(i) if callable(a) else a for a in args)], "setup": s} for i, s in enumerate(setups)]
    return {"name": name, "ret": ret, "builds": [at.__globals__["store_build"]()], "inputs": inputs,
            "fakes": fakes or {}, "observe": observe or {}}


def strings():
    out = []
    for size, split in ((0, 0), (5, 0), (3, 4), (12, 0), (40, 0), (2, 40)):
        for zero in (0, 2, 4, 11, None):
            def run(w, size=size, split=split, zero=zero, n=len(out)):
                rnd = random.Random(n)
                data = bytearray(rnd.choice((0x41, 0x92, 0x27, 0xFF, 0x20)) for _ in range(0x100))
                if zero is not None:
                    data[zero + n % 2] = 0
                message(w, size, split, n % 2, data=bytes(data))
                w.write(OUT, b"\x55" * 0x40)
            out.append(run)
    return out


def data_reads():
    """The length is that of the input's index: see LENGTHS."""
    out = []
    for size, split, readcount in ((16, 0, 0), (16, 0, 9), (4, 12, 2), (4, 12, 4), (4, 12, 7), (0, 3, 0)):
        for _ in LENGTHS:
            def run(w, a=(size, split, readcount), n=len(out)):
                message(w, *a, seed=n)
                w.write(OUT, b"\x55" * 0x40)
            out.append(run)
    return out


LENGTHS = (0, 1, 2, 5, 9, 10, 16)


def pinned(case, args, index=None):
    """The input's arguments at these positions: at a known place, which setup can fill. index: one that is 0 to 8."""
    for n, inp in enumerate(case["inputs"]):
        for i, value in args.items():
            inp["args"][i] = value
        if index is not None:
            inp["args"][index] = n % 9
    return case


def user_command(w, rnd):
    f = lambda *v: struct.pack("<f", rnd.choice(v))
    w.write(OUT, b"\x55" * 0x40)
    w.write(STATE + 0x18, struct.pack("<I", rnd.choice((4, 4, 4, 6, 3, 0))))
    w.write(STATE + 0xFC, struct.pack("<I", rnd.choice((0, 4, 8, 12, 3))))
    w.write(STATE + 0x90, f(0.0, -0.0, 0.5, -0.5, float("nan")))
    w.write(STATE + 0x1E0, f(0.0, 1.0, 0.25, -0.0, float("nan")))
    w.write(STATE + 0xC, struct.pack("<I", rnd.choice((0x8000, 0x7FFF, 0xFFFFFFFF, 0))))
    w.write(STATE + 0x98, struct.pack("<3f", *(rnd.uniform(-400, 400) for _ in "xyz")))
    w.write(STATE + 0x1F8, struct.pack("<3f", *(rnd.uniform(-400, 400) for _ in "xyz")))
    w.write(STATE + 0x1B8, struct.pack("<I", rnd.getrandbits(32)))
    w.write(STATE + 0x1A4, struct.pack("<I", rnd.getrandbits(32)))
    w.write(STATE + 0x530, struct.pack("<I", rnd.getrandbits(32)))


def field(w, rnd):
    fields = b"".join(struct.pack("<QiiiB3x", 0, 8 * i + rnd.randrange(8), rnd.choice((0, 1, 2, 3, 4, 5, 8, 9, -1)), 0, 0)
                      for i in range(9))
    w.write(DATA, fields)
    w.write(STATE, rnd.randbytes(0x80))
    w.write(OUT, b"\x55" * 0x80)


def delta(w, rnd):
    """Playing a demo or not, and whether from (the third or the fourth argument) and to are there."""
    state.update(n=0, m=w.m)
    w.write(at(0x1425A3308), struct.pack("<I", rnd.choice((2, 2, 0, 1, 3))))
    w.write(OUT, b"\x55" * 0x200)
    for i in range(32):
        w.write(POOL + 0x100 * i, struct.pack("<QI", POOL + 0x18 * i, 3 + i))
    w.write(STATE, rnd.randbytes(0x40))


def snapshot(w, rnd):
    delta(w, rnd)
    w.write(DATA, rnd.randbytes(0x19) + bytes([rnd.randrange(2)]) + rnd.randbytes(0x20))  # demoSnapshot


def some_null(case, positions):
    for n, inp in enumerate(case["inputs"]):
        for k, i in enumerate(positions):
            if n >> k & 1:
                inp["args"][i] = ("q", 0)
    return case


state = {"n": 0, "m": None}


def record(m, data):
    """Something a call was given that its arguments don't show, or that it was made: in memory that is compared."""
    m.program_write(OUT + 0x1000 + 0x200 * state["n"], (data + b"\0" * 0x200)[:0x200])
    state["n"] += 1


def huffman(w, rnd):
    state.update(n=0, m=w.m)
    w.u32(at(0x14449E974), rnd.choice((0, 0, 1)))
    state["restart"] = rnd.random() < 0.3
    w.u32(at(0x1421E448C), 7777)
    w.write(at(0x142085870), b"\x77" * 0x8020)


def build_tree(mu):
    record(state["m"], b"build")
    if state["restart"]:  # the only way to the second Sys_Milliseconds' first-call branch
        state["m"].program_write(at(0x14449E974), b"\0" * 4)


def time_get_time(m, mu):
    record(m, b"time")
    mu.reg_write(X.UC_X86_REG_RAX, 1000 + 3 * state["n"])


def from_state(register, size):
    """The state a delta starts from: a pointer the caller was given, or zeroed bytes on its stack."""
    def run(mu):
        pointer = mu.reg_read(register)
        on_stack = STACK <= pointer < STACK + STACK_SIZE
        record(state["m"], bytes(mu.mem_read(pointer, size)) if on_stack else struct.pack("<Q", pointer))
        return 7
    return run


def removal():
    out = []
    for size, maxsize in ((0, 0), (0, 1), (0, 2), (3, 4), (3, 3), (3, 8)):
        for bit in (0, 1, 7, 13, 16, 23):
            for _ in range(2):
                def run(w, size=size, maxsize=maxsize, bit=bit, n=len(out)):
                    message(w, size, 0, 0, bit, maxsize=maxsize, seed=n)
                    w.write(STATE, struct.pack("<I", n * 77))
                out.append(run)
    return out


removals = removal()


def lists(mu):
    """A field list each time, by type and by whether a demo is played."""
    return POOL + 0x100 * ((mu.reg_read(X.UC_X86_REG_RCX) & 7) * 2 + (mu.reg_read(X.UC_X86_REG_RDX) & 1))


def deltas(name, size, write):
    given = X.UC_X86_REG_R9 if write else X.UC_X86_REG_R8
    fakes = {"MSG_GetNetFieldList": lists,
             **({"MSG_WriteDeltaStruct": from_state(given, size), "MSG_WriteEntityRemoval": from_state(X.UC_X86_REG_R8, size)}
                if write else {"MSG_ReadDeltaFields": from_state(given, size)})}
    # who removes an entity isn't read: the Store passes the null state on instead of the snapshot
    observe = {"MSG_WriteDeltaStruct": "qqixqiiiqii", "MSG_WriteEntityRemoval": "xqxib"} if write else \
        {"MSG_ReadDeltaFields": "qixqiqi"}
    made = auto(name, seeds=96, setup=snapshot if write else delta, fakes=fakes, observe=observe)
    return some_null(pinned(made, {0: ("q", DATA)}) if write else made, (3, 4) if write else (2,))


CASES = [
    case("MSG_ReadByte", readers()),
    case("MSG_ReadShort", readers(), fakes=SWAP),
    case("MSG_ReadLong", readers(), fakes=SWAP),
    case("MSG_ReadInt64", readers(), ret="uint64", fakes=SWAP),
    case("MSG_ReadBit", bits()),
    case("MSG_ReadString", strings() * 3, (("q", OUT), lambda i: (1, 6, 32)[i // 30]), "uint64"),
    case("MSG_ReadData", data_reads(), (("q", OUT), lambda i: LENGTHS[i % len(LENGTHS)]), "void"),
    pinned(auto("MSG_SetDefaultUserCmd", seeds=200, setup=user_command), {0: ("q", STATE), 1: ("q", OUT)}),
    pinned(auto("MSG_CopyFieldOver", seeds=200, setup=field), {0: ("q", DATA), 1: ("q", STATE), 2: ("q", OUT)}, 3),
    auto("MSG_ReadNumFieldsSkipped", ranges={1: (1, 4)}, values=(7, 15), seeds=200,
         fakes={"MSG_ReadBits": lambda mu: state["bits"].choice((1, 3, 7, 7, 15, 15, 0, 5, -1))},
         setup=lambda w, rnd: state.update(bits=random.Random(rnd.random()))),
    auto("MSG_InitHuffman", setup=huffman, fakes={"Huff_BuildFromData": build_tree},
         imports={"winmm.dll!timeGetTime": (time_get_time, 0)}),
    case("MSG_WriteEntityRemoval", removals, (("q", MSG), ("q", STATE), lambda i: 5 + i, lambda i: i % 2), "void",
         # it doesn't read the snapshot's information, and the original leaves its register as it was
         {"MSG_WriteEntityIndex": lambda mu: 0}, {"MSG_WriteEntityIndex": "xqii"}),
    deltas("MSG_ReadDeltaClient", 0x120, False), deltas("MSG_ReadDeltaActor", 0x64, False),
    deltas("MSG_WriteDeltaClient", 0x120, True), deltas("MSG_WriteDeltaActor", 0x64, True),
]
