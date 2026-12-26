"""clientscript/cscr_memorytree.cpp and cscr_stringlist.cpp, Store build: the script strings' memory and their hash table.

The memory's free blocks and the strings are made up as the original's own functions would leave them: the trees through
a model of MT_AddMemoryNode, the hash table's rings through one of the table. What an input leaves is compared whole.
"""
import random
import struct
import zlib

import test_dvar_store as dvars
from harness import OBJECTS
from store_globals import at
from test_dvar_store import argument, called, one, record, some, state, text, tolower
from test_ui_emblem_store import memcmp
from unicorn import x86_const as X

GLOB = 0x142275680   # gScrMemTreeGlob
HEADS = OBJECTS + 0x10000
NODES = OBJECTS + 0x20000       # the 0x10000 nodes, of which the lowest 0x5000 are there
TABLE = OBJECTS + 0xA0000       # the hash table
NODE_COUNT = 0x10000
LIMIT = 0x5000
MISC = OBJECTS + 0x11000
NUMBER_BITS = [bin(i).count("1") for i in range(256)]
LEFT_BITS = [8 if not i else (i & -i).bit_length() - 1 for i in range(256)]
LOG_BITS = [i.bit_length() for i in range(256)]
K = "kernel32.dll!"


def section(what):
    def run(m, mu):
        record(what, argument(mu, 0))
    return run


IMPORTS = {K + "EnterCriticalSection": (section(b"enter"), 1), K + "LeaveCriticalSection": (section(b"leave"), 1),
           "vcruntime140.dll!memcmp": (memcmp, 0), "api-ms-win-crt-string-l1-1-0.dll!tolower": (tolower, 1)}


def fatal(mu):
    record(b"Com_Error", dvars.formatted(mu, 1))
    mu.reg_write(X.UC_X86_REG_RAX, 0)
    state["m"].end_call()


# ---- the memory tree
def score(num):
    left = NODE_COUNT - num
    high, low = left >> 8 & 0xFF, left & 0xFF
    bits = LEFT_BITS[low] + (LEFT_BITS[high] if not low else 0)
    return left - NUMBER_BITS[high] - NUMBER_BITS[low] + (1 << bits)


class Tree:
    """The free blocks: node -> [below, above]."""

    def __init__(self):
        self.nodes, self.heads = {}, [0] * 17

    def add(self, new, size):
        place, number, level = ("head", size), 0, NODE_COUNT
        get = lambda p: self.heads[p[1]] if p[0] == "head" else self.nodes[p[0]][p[1]]

        def put(p, x):
            if p[0] == "head":
                self.heads[p[1]] = x
            else:
                self.nodes[p[0]][p[1]] = x
        node = get(place)
        while node:
            if score(node) < score(new):
                put(place, new)
                self.nodes[new] = list(self.nodes[node])
                above = new
                while node:
                    level >>= 1
                    place, number = ((above, 0), number - level) if node < number else ((above, 1), number + level)
                    below = get(place)
                    put(place, node)
                    self.nodes[node] = list(self.nodes.get(below, (0, 0)))
                    above, node = node, below
                return
            level >>= 1
            place, number = ((node, 0), number - level) if new < number else ((node, 1), number + level)
            node = get(place)
        put(place, new)
        self.nodes[new] = [0, 0]


def blocks(rnd, full=False):
    """Free blocks that don't overlap, some next to each other's other halves; none of the largest sizes when full."""
    tree, free, used = Tree(), {}, set()
    most = rnd.choice((None, None, 0, 1))  # one crowded tree
    for _ in range(rnd.choice((0, 3, 12, 40))):
        size = rnd.choice((0, 0, 1, 1, 2, 3, 5, 7)) if most is None else most
        start = rnd.randrange(1, (0x100, 0x1000, LIMIT)[rnd.randrange(3)] >> size) << size
        if rnd.random() < 0.4:
            start = rnd.randrange(1, LIMIT >> 8) << 8  # its score has bits of the high byte
        cells = range(start, start + (1 << size))
        if start + (1 << size) > LIMIT or used.intersection(cells):
            continue
        used.update(cells)
        free.setdefault(size, []).append(start)
        tree.add(start, size)
    return tree, free


def memory(w, rnd, tree):
    dvars.begin(w, rnd)
    w.u64(GLOB, NODES)
    w.write(GLOB + 0x80, bytes(LEFT_BITS) + bytes(NUMBER_BITS) + bytes(LOG_BITS))
    w.u64(GLOB + 0x380, HEADS)
    w.write(HEADS, struct.pack("<17H", *tree.heads))
    for node, (below, above) in tree.nodes.items():
        w.write(NODES + 24 * node, struct.pack("<HH5I", below, above, *(rnd.getrandbits(32) for _ in range(5))))
    w.write(NODES, struct.pack("<6I", 0, *(rnd.getrandbits(32) for _ in range(5))))


def tree_case(name, args, ret="void", fakes=None, seeds=300):
    """args(rnd, free): the arguments, from the free blocks by size."""
    case = one(name, seeds, None, lambda rnd: [], ret, fakes, imports=IMPORTS)
    for i, inp in enumerate(case["inputs"]):
        rnd = random.Random(f"{name} {i} blocks")
        tree, free = blocks(rnd)
        inp["args"] = args(rnd, free)
        if i % 4 == 3 and "Remove" in name:
            # a free block's sons are in this order in no tree that MT_AddMemoryNode makes, but the code has both ways
            for size, head in enumerate(tree.heads):
                top = tree.nodes[head][1] if head else 0  # the head has no lower son
                while top and not all(tree.nodes[top]):
                    top = max(tree.nodes[top])
                if top:
                    tree.nodes[top].reverse()
                    inp["args"] = [head, size][2 - len(inp["args"]):]
                    break
        inp["setup"] = lambda w, tree=tree, i=i: memory(w, random.Random(i), tree)
    return case


def a_free_one(rnd, free):
    if free and rnd.random() < 0.85:
        size = rnd.choice(list(free))
        return [rnd.choice(free[size]), size]
    return [rnd.randrange(1, 0x100), rnd.randrange(8)]


def a_used_one(rnd, free):
    cells = {c for size, starts in free.items() for s in starts for c in range(s, s + (1 << size))}
    while True:
        size = rnd.randrange(6)
        start = rnd.randrange(1, rnd.choice((0x100, LIMIT)) >> size) << size
        if not cells.intersection(range(start, start + (1 << size))):
            return [start, size]


def bytes_of(size, rnd):
    """A count of bytes that takes a block of this size."""
    nodes = 1 if not size else rnd.randrange((1 << size - 1) + 1, (1 << size) + 1)
    return rnd.randrange(24 * nodes - 23, 24 * nodes + 1)


def freed(rnd, free):
    if free and rnd.random() < 0.7:  # the other half of a free block, so that they join
        size = rnd.choice(list(free))
        other = rnd.choice(free[size]) ^ 1 << size
        cells = {c for s, starts in free.items() for x in starts for c in range(x, x + (1 << s))}
        if other and not cells.intersection(range(other, other + (1 << size))):
            return [other, bytes_of(size, rnd)]
    start, size = a_used_one(rnd, free)
    return [start, bytes_of(size, rnd)]


def no_memory(mu):
    record(b"MT_AllocationError", text(mu, argument(mu, 0)), argument(mu, 1) & 0xFFFFFFFF)


def thread(m, mu):
    record(b"thread")
    mu.reg_write(X.UC_X86_REG_RAX, 7)


def errors(w, rnd):
    dvars.begin(w, rnd)
    w.u32(0x14406FC18, rnd.choice((7, 8)))  # the server's thread


def head_block(rnd, free):
    return [rnd.choice(list(free)) if free else 0]


CASES = [
    tree_case("MT_AddMemoryNode", a_used_one),
    tree_case("MT_RemoveMemoryNode", a_free_one, "bool"),
    tree_case("MT_RemoveHeadMemoryNode", head_block),
    tree_case("MT_AllocIndex", lambda rnd, free: [rnd.choice((1, 24, 25, 48, 100, 1000, 3000, 0x1000))], "uint", {"MT_AllocationError": no_memory}),
    tree_case("MT_FreeIndex", freed, fakes={"MT_AllocationError": no_memory}, seeds=500),
    tree_case("MT_GetSize", lambda rnd, free: [rnd.choice((1, 24, 25, 6144, 6145, 6168, 6169, 0xFFFF, 0x10000, 0x7FFFFFFF, rnd.randrange(1, 0x10000)))],
              "int", {"MT_AllocationError": no_memory}),
    one("MT_AllocationError", 40, errors, lambda rnd: [b"a function\0", rnd.randrange(100000)], fakes={
        "Com_Error": fatal, "Scr_SetErrorMessage": lambda mu: record(b"message", argument(mu, 0) & 0xFFFFFFFF, text(mu, argument(mu, 1))),
        "Scr_DumpScriptVariables": called(b"dump", "i"), "Scr_ErrorInternal": called(b"error", "i")},
        imports={K + "GetCurrentThreadId": (thread, 0)}),
]

# ---- the strings
WORDS = [b"", b"a", b"b", b"axis", b"allies", b"tag_origin", b"some_longer_name", b"x" * 254, b"y" * 255, b"z" * 256, b"q" * 700]


def hashed(data):
    if len(data) >= 0x100:
        return (len(data) >> 2) % 0xBFFF + 1
    h = 0
    for c in data:
        h = h * 31 + (c - 256 if c > 127 else c) & 0xFFFFFFFF
    return h % 0xBFFF + 1


def crowd():
    """Texts of one hash: "aa" and "bB" have the same, and so do all that are made of them."""
    return [(a + b + c + d).encode() for a in ("aa", "bB") for b in ("aa", "bB") for c in ("aa", "bB") for d in ("aa", "bB")]


CROWD = crowd()
assert len({hashed(t + b"\0") for t in CROWD}) == 1


class Strings:
    """The hash table and the strings in it, each with its number, count and users; entries are [flags, next, value]."""

    def __init__(self, rnd, spare=6):
        self.table, self.strings, number = {}, {}, 1
        kept = rnd.sample(CROWD, rnd.randrange(6)) + rnd.sample(WORDS, rnd.randrange(len(WORDS)))
        rnd.shuffle(kept)
        rings = {}
        for word in kept:
            rings.setdefault(hashed(word + b"\0"), []).append(number)
            self.strings[number] = [word, rnd.choice((1, 1, 2, 5)), rnd.choice((0, 0, 1, 2, 4, 6))]
            number += (len(word) + 5 + 23) // 24
        others = [i for i in list(range(1, 60)) + [hashed(w + b"\0") for w in (b"axis", b"new", CROWD[0])] if i not in rings]
        for h, ring in rings.items():
            places = [h]
            for _ in ring[1:]:
                places.append(others.pop(rnd.randrange(len(others))) if rnd.random() < 0.8 else others.pop())
            for i, (place, value) in enumerate(zip(places, ring)):
                self.table[place] = (0x10000 if i else 0x20000, places[(i + 1) % len(places)], value)
        free = [i for i in others if i not in self.table]
        rnd.shuffle(free)
        free = free[:rnd.choice((0, spare, len(free)))] if rnd.random() < 0.2 else free
        self.free = free
        ring = [0] + free
        for i, place in enumerate(ring):
            self.table[place] = (0, ring[(i + 1) % len(ring)], ring[i - 1])

    def write(self, w):
        w.u64(0x142275610, NODES)
        w.write(0x140A56900, struct.pack("<QQQ", TABLE, 1, 0x1234))
        for place, (flags, following, value) in self.table.items():
            w.write(TABLE + 8 * place, struct.pack("<II", flags | following, value))
        for number, (word, count, users) in self.strings.items():
            w.write(NODES + 24 * number, struct.pack("<HBB", count, users, len(word) + 1 & 0xFF) + word + b"\0")


def text_case(name, args, ret="uint", fakes=None, seeds=400, before=None, imports=IMPORTS):
    """args(rnd, strings): the arguments."""
    case = one(name, seeds, None, lambda rnd: [], ret, fakes, imports=imports)
    for i, inp in enumerate(case["inputs"]):
        rnd = random.Random(f"{name} {i} strings")
        strings = Strings(rnd)
        inp["args"] = args(rnd, strings)

        def run(w, strings=strings, i=i):
            dvars.begin(w, random.Random(i))
            strings.write(w)
            if before:
                before(w, random.Random(i), strings)
        inp["setup"] = run
    return case


def some_text(rnd, strings):
    kept = [word for word, count, users in strings.strings.values()]
    return rnd.choice(kept) if kept and rnd.random() < 0.6 else rnd.choice(WORDS + CROWD + [b"new", b"other", b"\xe9t\xe9"])


def with_length(*between):
    def args(rnd, strings):
        word = some_text(rnd, strings)
        return [word + b"\0", *(b(rnd) for b in between), len(word) + 1]
    return args


def new_block(mu):
    record(b"node", argument(mu, 0) & 0xFFFFFFFF)
    return 0x4000 + state["rnd"].randrange(64) | state["rnd"].choice((0, 0x30000))


def to_free(rnd, strings):
    if not strings.strings:
        return [1, ("q", NODES + 24), 1]
    number = rnd.choice(list(strings.strings))
    return [number, ("q", NODES + 24 * number), len(strings.strings[number][0]) + 1]


def gone(w, rnd, strings):
    """The strings' counts are down to none, but for one that is taken again."""
    for number in strings.strings:
        w.write(NODES + 24 * number, struct.pack("<H", rnd.choice((0, 0, 0, 0, 0, 1))))


LONG = OBJECTS + 0x110000


def quiet_tolower(m, mu):
    """tolower without a record of each call: a long text has too many."""
    c = argument(mu, 0) & 0xFFFFFFFF
    mu.reg_write(X.UC_X86_REG_RAX, c + 32 if 65 <= c <= 90 else c)


def long_text(w, rnd, strings):
    w.write(LONG, b"W" * 8192 + b"\0")


def of_length(n):
    """A text too long for the stack."""
    return "q", LONG + 8192 - n


def upper(rnd, strings):
    return some_text(rnd, strings).upper().replace(b"\xe9", b"\xe8")


def replaced(rnd, strings):
    return [("q", MISC + 0x20 * rnd.randrange(3)), rnd.choice(list(strings.strings) + [0]) if strings.strings else 0]


def with_users(rnd, strings):
    word = upper(rnd, strings)
    text, length = rnd.choice(((word + b"\0", len(word) + 1), (of_length(8191), 8192), (of_length(8192), 8193)))
    return [text, rnd.randrange(9), length if rnd.random() < 0.9 else 0]


def replacing(w, rnd, strings):
    numbers = list(strings.strings) or [0]
    for i in range(3):
        w.write(MISC + 0x20 * i, struct.pack("<HH", 0 if i == 2 else rnd.choice(numbers), 0xBEEF))


def brief(data):
    """Enough of a long text to compare it."""
    return data if len(data) < 1000 else data[:32] + struct.pack("<II", len(data), zlib.crc32(data))


FREES = {"SL_FreeString": called(b"free string", *"iqi")}
GETS = {"SL_GetStringOfSize": lambda mu: (record(b"string", brief(bytes(mu.mem_read(argument(mu, 0), argument(mu, 2) & 0xFFFF))), argument(mu, 1) & 0xFFFFFFFF,
                                                 argument(mu, 2) & 0xFFFFFFFF), 77)[1]}


def free_and_refill(mu):
    """SL_FreeString, which may put another string into its ring's first entry."""
    record(b"free string", argument(mu, 0) & 0xFFFFFFFF, argument(mu, 1), argument(mu, 2) & 0xFFFFFFFF)
    for i, place in enumerate(sorted(state["heads"])):
        flags, value = struct.unpack("<II", bytes(mu.mem_read(TABLE + 8 * place, 8)))
        if value == argument(mu, 0) & 0xFFFFFFFF:
            again = state["rnd"].choice(state["numbers"])
            state["m"].program_write(TABLE + 8 * place, struct.pack("<II", flags if value % 3 else 0, again))
            if value % 2:
                state["m"].program_write(0x140A56910, struct.pack("<Q", TABLE + 8 * place))


def held(w, rnd, strings):
    state["heads"] = [p for p, (flags, following, value) in strings.table.items() if flags]
    state["numbers"] = list(strings.strings) or [1]


CASES += [
    text_case("GetHashCode", with_length()),
    text_case("SL_FindStringOfSize", with_length()),
    text_case("SL_FindLowercaseString", lambda rnd, strings: [rnd.choice((upper(rnd, strings) + b"\0", of_length(8190), of_length(8191), of_length(8192)))],
              fakes={"SL_FindStringOfSize": lambda mu: (record(b"find", bytes(mu.mem_read(argument(mu, 0), 200)), argument(mu, 1) & 0xFFFFFFFF), 5)[1]}, seeds=60, before=long_text, imports={**IMPORTS, "api-ms-win-crt-string-l1-1-0.dll!tolower": (quiet_tolower, 1)}),
    text_case("SL_GetLowercaseStringOfSize", with_users, fakes={**GETS, "Com_Error": fatal}, seeds=60, before=long_text, imports={**IMPORTS, "api-ms-win-crt-string-l1-1-0.dll!tolower": (quiet_tolower, 1)}),
    text_case("SL_GetStringOfSize", with_length(lambda rnd: rnd.choice((0, 1, 2, 4))), fakes={
        "MT_AllocIndex": new_block, "Scr_DumpScriptVariables": called(b"dump", "i"), "Com_Error": fatal}, seeds=900),
    text_case("SL_FreeString", to_free, "void", {"MT_FreeIndex": called(b"free node", *"ii")}, seeds=700, before=gone),
    text_case("Scr_SetString", replaced, "void", FREES, before=replacing),
    text_case("SL_GetStringForInt", lambda rnd, strings: [rnd.choice((0, 5, 10, -1, -10, 0x7FFFFFFF, -0x80000000, rnd.randrange(-10 ** 9, 10 ** 9)))],
              fakes=GETS, seeds=80),
    text_case("SL_GetStringForVector", lambda rnd, strings: [struct.pack("<3f", *(rnd.choice((0.0, -1.5, 100.0, 1e9)) for _ in range(3)))], seeds=60, fakes={
        **GETS, "sprintf": lambda mu: (record(b"sprintf", dvars.formatted(mu, 1)), state["m"].program_write(argument(mu, 0), b"(1, 2, 3)\0"), 9)[2]}),
    text_case("SL_ShutdownSystem", lambda rnd, strings: [rnd.choice((1, 2, 4))], "void", {"SL_FreeString": free_and_refill}, seeds=40, before=held),
]
for _case in CASES:
    _case["builds"] = ["t6mp_msstore"]
