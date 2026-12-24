"""xanim/xanim.cpp, Store build: making animation trees, the search for an animation among a tree's infos (g_xAnimInfo,
0x50 bytes each: next A, children C, parent E, animIndex 10, animToModel 12, flags 18, state 20), clearing and setting
weights, and an animation's movement."""
import random
import struct

import test_dvar_store as dvars
from harness import OBJECTS, STACK, STACK_SIZE
from store_globals import at
from test_dvar_store import NAMES, argument, called, one, record, some, state
from unicorn import x86_const as X

WORLD = OBJECTS + 0x140000
ANIMS, TREE, DOBJ, PARTS, OUT, DEBUG, HUNK, COPIES = (WORLD + 0x1000 * i for i in range(8))
INFO = at(0x144211840)


def world(w, rnd):
    dvars.begin(w, rnd)
    w.write(ANIMS, struct.pack("<QIIQQ", NAMES, 16, 0, 0, DEBUG if rnd.random() < 0.7 else 0) + b"".join(
        struct.pack("<5H6xHH4x", 1, rnd.choice((0, 0, 2)), 0, 0, rnd.choice((0, 0, rnd.randrange(16))) if rnd.random() < 0.3 else i // 2,
                    rnd.choice((0, 0x10, 0x51)), rnd.randrange(16)) for i in range(32)))
    w.write(PARTS, struct.pack("<Q12x3?", 0, rnd.random() < 0.5, rnd.random() < 0.5, rnd.random() < 0.6))
    w.write(DEBUG, bytes(0x100))
    w.write(HUNK, struct.pack("<i", rnd.randrange(5)))
    w.u64(at(0x1421616B0), HUNK)
    for i in range(5):  # any function will do: it is replaced
        w.u64(at(0x140A55FA0) + 0x28 * i + 0x18, at(0x1404656E0))
    # a tree of infos: every one but the first is a child of one before it
    count = rnd.choice((1, 3, 8, 14))
    parent = [0, 0] + [max(1, n - rnd.choice((1, 1, 2, 5))) for n in range(2, count + 1)]
    kids = {n: [c for c in range(2, count + 1) if parent[c] == n] for n in range(1, count + 1)}
    infos = [None] * (count + 1)
    for n in range(1, count + 1):
        siblings = kids.get(parent[n], []) if n > 1 else []
        after = siblings.index(n) + 1 if n in siblings else 0
        infos[n] = struct.pack("<HhHHHHHHHH4xHH4x8f", 9, 9, 9, 9, 0, siblings[after] if 0 < after < len(siblings) else 0,
                                kids[n][0] if kids[n] else 0, parent[n], rnd.randrange(6), rnd.choice((0, 0, 3)),
                                rnd.choice((0, 0x40, 0x41, 1)), 0, *[2.5] * 8) + bytes(0x10)
    infos[0] = b"\x33" * 0x50
    w.write(INFO, b"".join(infos))
    w.write(TREE, struct.pack("<QHh", ANIMS, 1 if rnd.random() < 0.95 else 0, 0))
    w.write(DOBJ, struct.pack("<Q", TREE if rnd.random() < 0.9 else 0))
    w.write(OUT, b"\x55" * 0x40)


def alloc(mu):
    record(b"alloc", argument(mu, 0), argument(mu, 1) & 0xFFFFFFFF, argument(mu, 2) & 0xFFFFFFFF, dvars.text(mu, argument(mu, 3)))
    return COPIES + 0x40


def bits(mu, i):
    return mu.reg_read((X.UC_X86_REG_XMM0, X.UC_X86_REG_XMM1, X.UC_X86_REG_XMM2, X.UC_X86_REG_XMM3)[i]) & 0xFFFFFFFF


def movement(lanes):
    def run(mu):
        record(b"movement %d" % lanes, argument(mu, 0), bits(mu, 1))
        rnd = state["rnd"]
        m = state["m"]
        m.program_write(argument(mu, 2), struct.pack(f"<{lanes}f", *(rnd.uniform(-32767, 32767) for _ in range(lanes))))
        m.program_write(argument(mu, 3), struct.pack("<4f", *(rnd.uniform(-100, 100) for _ in range(4))))
    return run


def parts(mu):
    """XAnimCalcAbsDeltaParts from XAnimGetAbsDelta: into zeroes on its stack."""
    out = argument(mu, 3)
    record(b"parts", argument(mu, 0), bits(mu, 1), bits(mu, 2), bytes(mu.mem_read(out, 32)))
    q = state["rnd"].choice(((0.0, 0.0, 0.0, 0.0), (0.0, 0.0, 0.6, 0.8), (1e-30, 0.0, 0.0, 0.0), (float("nan"), 0.0, 0.0, 1.0), (0.5, -0.5, 0.5, -0.5)))
    state["m"].program_write(out, struct.pack("<8f", *q, 1.0, 5.0, -6.0, 7.5))


def append(mu):
    position = argument(mu, 2)
    record(b"append", argument(mu, 0), argument(mu, 1) & 0xFFFFFFFF, bytes(mu.mem_read(position, 4)), dvars.formatted(mu, 3))
    state["m"].program_write(position, struct.pack("<i", 7 + state["n"]))
    return 0


def display(mu):
    # the size (the fifth argument) isn't set by the original: the Store's always takes 2048
    record(b"display", argument(mu, 0), *(argument(mu, i) & 0xFFFFFFFF for i in (1, 2)), argument(mu, 3),
           bytes(mu.mem_read(argument(mu, 5), 4)))
    state["m"].program_write(argument(mu, 5), struct.pack("<i", 77))


def error(mu):
    record(b"error", argument(mu, 0) & 0xFFFFFFFF, dvars.text(mu, argument(mu, 1)))
    if state["rnd"].random() < 0.5:
        state["m"].end_call()


def node(mu):
    record(b"node", argument(mu, 0), argument(mu, 1) & 0xFFFFFFFF, bits(mu, 2), bits(mu, 3), *(argument(mu, i) & 0xFFFFFFFF for i in (4, 5, 6, 7)))
    return 1


ALLOC = {"Hunk_AllocAlign": alloc, "Com_Error": error}
q = lambda x: lambda rnd: ("q", x)
f = lambda *v: lambda rnd: ("f", rnd.choice(v))
n = lambda k: lambda rnd: rnd.randrange(k)
name = lambda rnd: ("q", NAMES + 0x100 * rnd.randrange(8))


def xanim(function, args, ret="void", seeds=200, fakes=None, observe=None):
    return one(function, seeds, world, lambda rnd: [a(rnd) for a in args], ret, fakes, observe)


CASES = [
    xanim("XAnimFindData_FastFile", [name, n(1)], "uint64", 20, {"DB_FindXAssetHeader": called(b"asset", *"isbi", result=some(0, PARTS))}),
    xanim("XAnimCreate", [q(ANIMS), n(16), name], fakes=dict(ALLOC, XAnimFindData_FastFile=called(b"find", "s", result=some(PARTS))),
          observe={"XAnimFindData_FastFile": "sq"}),
    xanim("XAnimBlend", [q(ANIMS), n(16), name, n(12), n(5), lambda rnd: rnd.choice((0, 0x10, 0x10, 0x30, 0x20))], seeds=400, fakes=ALLOC),
    xanim("XAnimCalcAbsDeltaParts", [q(PARTS), f(1.0, 0.25, 0.0), f(0.0, 0.5, 1.0), q(OUT)],
          fakes={"XAnim_CalcDeltaForTime": movement(2), "XAnim_CalcDelta3DForTime": movement(4)}),
    xanim("XAnimGetInfoIndex", [q(TREE), n(7)], "uint", 1500),
    xanim("DObjDisplayAnimToBuffer", [q(DOBJ), name, q(OUT), n(9)], fakes={"Com_sprintf": dvars.sprintf, "Com_sprintfPos": append, "XAnimDisplay": display}),
    xanim("XAnimGetAbsDelta", [q(ANIMS), n(16), q(OUT), q(OUT + 0x10), f(0.0, 0.5)], fakes={"XAnimCalcAbsDeltaParts": parts}),
    xanim("XAnimClearTreeGoalWeightsInternal", [q(TREE), lambda rnd: 1 + rnd.randrange(3), f(0.0, 0.2), n(2), n(5)], seeds=300,
          fakes={"XAnimClearGoalWeightInternal": lambda mu: record(b"clear", argument(mu, 0), argument(mu, 1) & 0xFFFFFFFF, bits(mu, 2),
                                                                   argument(mu, 3) & 0xFFFFFFFF, argument(mu, 4) & 0xFFFFFFFF)}),
    xanim("XAnimSetCompleteGoalWeight", [q(DOBJ), n(7), f(1.0, 0.001, 0.0009, 0.0, -1.0, float("nan")), f(0.0, 0.2), f(1.0, 2.0), n(9), n(4), n(2), n(6)],
          "int", 300, {"XAnimGetInfoIndex": called(b"index", *"qi", result=some(0, 1, 2)),
                       "XAnimAllocInfoIndex": called(b"new", *"qiii", result=some(3, 5)), "XAnimSetCompleteGoalWeightNode": node,
                       "XAnimRestart": lambda mu: (record(b"restart", argument(mu, 0), argument(mu, 1) & 0xFFFFFFFF, bits(mu, 2),
                                                          argument(mu, 3) & 0xFFFFFFFF), 4)[1]}),
]
