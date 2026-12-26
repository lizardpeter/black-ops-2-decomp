"""Store sound bank registration, reverse lookup and the two direct-mapped alias caches."""
from functools import partial

from unicorn import x86_const as X

from harness import OBJECTS
from store_globals import BUILD, at

BUILDS = ("t6mp_msstore", "t6zm_msstore", "t6sp_msstore")
BUILD = BUILD if BUILD in BUILDS else BUILDS[0]
SB = at(0x14250C780, BUILD)
COUNT, BANKS, PATCHES, GATE = (SB + n for n in (0x50810, 0x50818, 0x50918, 0x50962))
CACHE, MISSING = SB + 0x6D500, SB + 0x71500
INIT, DEFAULT = at(0x1424A3584, BUILD), at(0x1424A35D0, BUILD)
ID = 0xDEADBEFF


def section(name):
    def invoke(m, mu):
        m.observed.append((name, mu.reg_read(X.UC_X86_REG_RCX), bytes(mu.mem_read(COUNT, 4)),
                           bytes(mu.mem_read(GATE, 1))))
    return invoke, 1


def case(name, inputs, ret="uint64", **more):
    return dict(name=name, inputs=inputs, ret=ret, builds=BUILDS,
                imports={f"kernel32.dll!{op}CriticalSection": section(op) for op in ("Enter", "Leave")}, **more)


def registration(w, count, patches):
    w.u32(COUNT, count)
    w.write(BANKS, b"\xCC" * 0x100)
    for i in patches:
        w.u64(PATCHES + 8 * i, OBJECTS + 0x10000 + i * 0x20)


def slots(w, mask):
    # SND_AliasCount scans even noncontiguous slots past bankCount.
    w.u32(COUNT, 1)
    for i in range(32):
        if mask & (1 << i):
            bank = OBJECTS + i * 0x2000
            w.u64(BANKS + 8 * i, bank)
            w.u32(bank + 8, 0x70000000 + i)


def aliases(w, n=2, mode="hit", flags=0, count=1, active=1, cache="empty"):
    w.u32(INIT, active)
    w.u32(COUNT, n)
    for i in range(n):
        bank = OBJECTS + i * 0x2000
        lists, index, head = bank + 0x1300, bank + 0x1400, bank + 0x1500
        w.u64(BANKS + 8 * i, bank)
        w.u32(bank + 8, 4)
        w.u64(bank + 0x10, lists)
        w.u64(bank + 0x18, index)
        w.u32(bank + 0x12D0, 7)
        # Hash bucket 3 collides, links to 1 which points to list 2.
        w.u32(index + 12, (1 << 16) | 0)
        w.u32(index + 4, 0xFFFF0002)
        w.u32(lists + 0x48, ID if mode != "miss" else 9)
        w.u64(lists + 0x50, head)
        w.u32(lists + 0x58, count)
        if i == n - 1:
            if mode == "loading":
                w.u32(bank + 0x12D0, 3)
                w.u32(head + 0x30, flags)
            elif mode == "empty":
                w.u32(bank + 8, 0)
            elif mode == "sentinel":
                w.u32(bank + 8, 0x10000)
    slot = ID & 1023
    if cache in ("hit", "collision"):
        w.u32(CACHE + 16 * slot, ID if cache == "hit" else ID ^ 1024)
        w.u64(CACHE + 16 * slot + 8, OBJECTS + 0xA000)
    if cache == "negative":
        w.u32(MISSING + 4 * slot, ID)
    for offset in (0x72500, 0x72504, 0x72508):
        w.u32(SB + offset, 0xFFFFFFFF)


def rows(w, mask):
    w.u32(COUNT, 4)
    w.u32(DEFAULT, 0x444)
    for i in range(4):
        if not (mask & (1 << i)):
            continue
        bank = OBJECTS + 0x2000 * i
        w.u64(BANKS + i * 8, bank)
        for offset, stride in ((0x20, 0x64), (0x30, 0x58)):
            rows = bank + offset * 0x10
            w.u32(bank + offset, i)
            w.u64(bank + offset + 8, rows)
            for j in range(i):
                w.u32(rows + stride * j + 0x20, (ID, 0x444, 0xABC)[j])


def hash_name(mu):
    name = mu.mem_read(mu.reg_read(X.UC_X86_REG_RCX), 1)
    if name == b"!":
        mu.mem_write(INIT, bytes(4))
    return 0 if name == b"?" else ID


ROW_CASES = [dict(args=[key], setup=partial(rows, mask=mask))
             for key in (ID, 0xABC, 0x444, 0) for mask in (0, 1, 5, 8, 15)]

CASES = [
    case("SNDL_AddBank", [dict(args=[OBJECTS], setup=partial(registration, count=n, patches=p))
                          for n in (0, 1, 31) for p in ((), (0, 3, 7), range(8))], "void",
         fakes={"SND_PatchApply": lambda mu: None}, observe={"SND_PatchApply": "q"}),
    case("SND_AliasCount", [dict(args=[], setup=partial(slots, mask=mask))
                            for mask in (0, 1, 0xFFFFFFFF, 0xAAAAAAAA, 0x80000000)], "uint"),
    case("SND_BankAliasLookup", [dict(args=[ID], setup=partial(aliases, n=n, mode=mode, flags=flags))
                                 for n in (0, 1, 2) for mode in ("hit", "miss", "empty", "loading")
                                 for flags in ((0, 0x8000, 0x10003, 0x18000) if mode == "loading" else (0,))] +
         [dict(args=[0xFFFF], setup=partial(aliases, n=1, mode="sentinel"))]),
    case("SND_BankAliasLookupCache", [[0]] + [dict(args=[ID], setup=partial(aliases, mode=mode, cache=cache))
                                              for mode in ("hit", "miss")
                                              for cache in ("empty", "negative", "hit", "collision")]),
    case("SND_FindAlias", [dict(args=[s], setup=partial(aliases, mode=mode, count=count, active=active))
                           for s in (0, b"\0", b"a\0", b"?\0", b"!\0")
                           for mode, count, active in (("hit", 1, 1), ("miss", 1, 1), ("hit", 0, 1), ("hit", 1, 0))],
         fakes={"SND_FindAliasId": hash_name}, observe={"SND_FindAliasId": "s"}),
    case("SND_GetDuckById", ROW_CASES),
    case("SND_GetRadverb", ROW_CASES),
    case("SND_FindRowRadverb", ROW_CASES),
]
