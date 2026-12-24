"""universal/com_stringtable.cpp, Store MP: .csv assets and the script commands that read them.

Tables are made up: few rows and columns, cells drawn from a handful of texts in differing case (some of which hash the
same because the lookup puts them in lower case), the cells' order sorted by hash as the game's is, and now and then a
cell without text or with another cell's hash.
"""
import functools
import random
import struct

import symbols
from auto import POOL, auto
from unicorn import x86_const as X

BUILD = "t6mp_msstore"
auto = functools.partial(auto, builds=[BUILD])
TABLE, VALUES, ORDER, TEXTS = POOL + 0x2000, POOL + 0x2100, POOL + 0x3000, POOL + 0x3400
WORDS = ("", "none", "None", "AXIS", "axis", "allies", "Kills", "deaths", "x", "\xe9t\xe9")
S = {}


def va(name, scope=""):
    return symbols.resolve(BUILD, f"t6s@universal/com_stringtable.cpp@{scope}@{name}")[0]


def reg(mu, r):
    return mu.reg_read(getattr(X, "UC_X86_REG_" + r))


def hashed(text, lower=True):
    h = 0x1505
    for c in text.encode("latin-1"):
        c = c - 256 if c > 127 else c
        h = (h * 33 + (c + 32 if lower and 65 <= c <= 90 else c)) & 0xFFFFFFFF
    return h


def signed(h):
    return h - (1 << 32) if h >> 31 else h


def text_at(i):
    return TEXTS + 24 * i  # string i + 1 of the script strings, made to start at TEXTS


def table(w, rnd, at=TABLE, most=7):
    """A table at TABLE; returns its rows, columns and the cells' (text index, hash)."""
    for i, word in enumerate(WORDS):
        w.write(text_at(i), word.encode("latin-1") + b"\0")
    rows, columns = rnd.randrange(most), rnd.randrange(5)
    words = rnd.sample(range(len(WORDS)), rnd.randrange(2, 6))
    cells = []
    for _ in range(rows * columns):
        word = rnd.choice(words)
        h = hashed(WORDS[word])
        if rnd.random() < 0.08:
            word = rnd.choice(words)  # two texts with one hash
        if rnd.random() < 0.05:
            h = 0  # nullptr's
        cells.append((None if rnd.random() < 0.08 else word, h))
    for i, (word, h) in enumerate(cells):
        w.write(VALUES + 16 * i, struct.pack("<QII", 0 if word is None else text_at(word), h, 0))
    order = sorted(range(len(cells)), key=lambda i: (signed(cells[i][1]), i % columns))
    w.write(ORDER, struct.pack(f"<{len(order)}h", *order))
    w.write(at, struct.pack("<QiiQQ", text_at(rnd.randrange(1, 4)), columns, rows, VALUES, ORDER))
    S.update(m=w.m, rnd=rnd, words=words, columns=columns, rows=rows)
    return rows, columns, cells


def lookup(name, args, **more):
    """A function given TABLE: `args` t the table, c a column, h a hash, v one of the words, V one or nullptr, r room for
    rows, n how many fit."""
    inputs = []
    for seed in range(400):
        rnd = random.Random(f"{name} {seed} lookup")
        out = []

        def pick(kind):
            if kind == "c":
                return rnd.choice((-1, 0, 0, 1, 1, 2, 3, 4)) & 0xFFFFFFFF
            if kind == "n":
                return rnd.randrange(5)
            if kind == "h":
                return hashed(rnd.choice(WORDS)) + rnd.choice((-1, 0, 0, 1)) & 0xFFFFFFFF
            if kind in "Vv" and rnd.random() < (0.4 if kind == "V" else 0.08):
                return ("q", 0)
            return ("q", {"t": TABLE, "r": POOL + 0x4000}.get(kind) or text_at(rnd.randrange(len(WORDS))))
        for kind in args:
            out.append(pick(kind))
        inputs.append({"args": out, "setup": lambda w, seed=seed: table(w, random.Random(f"{name} {seed} table"), most=9)})
    return {"name": name, "ret": "int", "builds": [BUILD], "inputs": inputs, "imports": IMPORTS, **more}


def compare(w, rnd):
    rows, columns, cells = table(w, rnd)
    w.write(TABLE, struct.pack("<Qi", 0, columns or 3))
    w.u64(va("s_sortTable"), TABLE)
    w.write(VALUES, b"".join(struct.pack("<QiI", 0, rnd.choice((-1, 0, 7, 0x7FFFFFFF)), 0) for _ in range(20)))
    w.write(POOL, struct.pack("<h", rnd.randrange(20)))
    w.write(POOL + 0x10, struct.pack("<h", rnd.randrange(20)))


def find_asset(mu):
    return S["found"]


CACHE = 16


def cache(w, rnd):
    """The cache with some of its slots used, for names that are asked for and ones that aren't."""
    base = va("s_stringTableCacheData")
    S.update(found=rnd.choice((TABLE, 0)))
    used = rnd.choice((0, 1, 3, 15, 16, 16))
    order = rnd.sample(range(used), used)
    for i in range(CACHE):
        name = rnd.choice(NAMES[:4]).lower() if rnd.random() < 0.2 else f"t{i}.csv"
        asset = POOL + 0x6000 + 0x40 * i
        kept = name if rnd.random() < 0.9 else "other.csv"  # another table loaded where the one kept was
        w.write(POOL + 0x7000 + 0x200 * i, kept.encode() + b"\0")
        w.write(asset, struct.pack("<Q", POOL + 0x7000 + 0x200 * i if rnd.random() < 0.9 else 0))
        w.write(base + 0x110 * i, struct.pack("<I", hashed(name, False)) + name.encode()[:255].ljust(260, b"\0") +
                struct.pack("<Q", asset if rnd.random() < 0.9 else 0))
        w.u64(base + 0x1100 + 8 * i, base + 0x110 * order[i] if i < used else 0)


NAMES = ("mp/StatsTable.csv", "t3.csv", "T12.CSV", "t0.csv", "A" * 255, "B" * 256, "c" * 257, "")


def core_names(w, rnd):
    done = rnd.random() < 0.5
    w.write(va("isTableInitialised", "StringTable_FindCoreAssetIndex"), bytes((done,)))
    if done:
        zero = rnd.random() < 0.3
        w.write(va("s_coresStringtableAssets"), struct.pack("<17I", *map(hashed, CORE)))
        if zero:
            w.write(va("s_coresStringtableAssets") + 8, bytes(4))  # nullptr's hash
        elif rnd.random() < 0.3:
            w.write(va("s_coresStringtableAssets"), struct.pack("<I", hashed(CORE[3])))  # one hash twice


CORE = ("mp/statstable.csv", "mp/statsmilestones1.csv", "mp/statsmilestones2.csv", "mp/statsmilestones3.csv",
        "mp/statsmilestones4.csv", "mp/globalcounters.csv", "mp/globalCounterRefs.csv", "mp/trackercolumns.csv",
        "sp/statstable.csv", "mp/rankicontable.csv", "mp/scoreinfo.csv", "mp/gametypesTable.csv",
        "zm/gamemodesTable.csv", "mp/rankicontable_zm.csv", "mp/gunlevels.csv", "zm/zm_statstable.csv",
        "mp/mtxitems.csv")

def vm(params=None):
    """The script VM with an argument of any type and room for values, or none."""
    def setup(w, rnd):
        table(w, rnd)
        S.update(found=rnd.choice((TABLE, TABLE, TABLE, 0)), n=0)
        pub = symbols.resolve(BUILD, "gScrVmPub")[0]
        stack = POOL + 0x5000
        for i in range(2):
            top = stack + 0x100 * i + 0x20
            w.write(top - 8, struct.pack("<4I", 7, 1, rnd.choice((7, 7, 2, 2, 2, 6, 0)), 3))
            w.u64(pub + 0x4440 * i + 8, top if rnd.random() < 0.1 else stack + 0x400)  # maxstack
            w.u64(pub + 0x4440 * i + 0x20, top)
            w.write(pub + 0x4440 * i + 0x2C, struct.pack("<II", rnd.randrange(3),
                                                          rnd.choice(params) if params else rnd.choice((0, 1, 1, 1, 2))))
        for i in range(17):
            w.u64(symbols.resolve(BUILD, "s_coreAssets")[0] + 8 * i, rnd.choice((0, TABLE)))
        w.u64(symbols.resolve(BUILD, "scrMemTreePub")[0], TEXTS - 4 - 24)
    return setup


def keep_asset(mu):
    """Fills in what the second argument points to with the table."""
    S["m"].program_write(reg(mu, "RDX"), struct.pack("<Q", S["found"]))
    return S["rnd"].random() < 0.9


def lower(m, mu):
    c = reg(mu, "RCX") & 0xFFFFFFFF
    mu.reg_write(X.UC_X86_REG_RAX, c + 32 if 65 <= c <= 90 else c)


IMPORTS = {"api-ms-win-crt-string-l1-1-0.dll!tolower": (lower, 0)}


def overflow(mu):
    """Sys_Error: the call ends here, with nothing returned."""
    mu.reg_write(X.UC_X86_REG_RAX, 0)
    S["m"].end_call()


def script(name, **more):
    return auto(name, "b", setup=vm((4, 4, 6, 6, 8, 8, 5)), seeds=300,
                fakes={"Scr_GetAssetFromScriptParam": keep_asset,
                       "Scr_GetConstString": lambda mu: S["rnd"].randrange(len(WORDS) + 1),
                       "Scr_GetInt": lambda mu: S["rnd"].choice((-1, 0, 0, 1, 1, 2, 3, 4)) & 0xFFFFFFFF},
                calls={"Scr_GetAssetFromScriptParam": "b:ix", **more.pop("calls", {})}, **more)


# StringTable_GetAsset copies a filename that isn't nullptr or nothing: it has taken its length by then, so the second
# (140466A3F) can't happen. No name of a core table is nullptr (140466CC8).
CASES = [
    {"name": "CellCompare", "ret": "int", "builds": [BUILD], "inputs": [
        {"args": [("q", POOL), ("q", POOL + 0x10)], "setup": lambda w, seed=seed: compare(w, random.Random(seed))}
        for seed in range(200)]},
    lookup("StringTable_FirstHashIndex", "th"),
    lookup("?StringTable_LookupRowNumForValue@@YAHPEBUStringTable@@HPEBD@Z", "tcv"),
    lookup("?StringTable_LookupRowNumForValue@@YAHPEBUStringTable@@HPEBDH1H1@Z", "tcvcVcV"),
    lookup("StringTable_Find", "trncvcV"),
    auto("StringTable_GetAsset", "sp", setup=cache, strings=NAMES, seeds=400, fakes={"DB_FindXAssetHeader": find_asset}),
    auto("StringTable_FindCoreAssetIndex", "s", setup=core_names, keep=("I_stricmp",), seeds=200,
         imports=IMPORTS, strings=CORE + ("MP/STATSTABLE.CSV", "Zm/Zm_StatsTable.csv", "mp/none.csv", "", None, None, None, None)),
    auto("Scr_GetAssetFromScriptParam", "bp", setup=vm(), seeds=300, calls={"StringTable_GetAsset": "v:sq"},
         fakes={"Scr_GetInt": lambda mu: S["rnd"].randrange(17), "Sys_Error": overflow, "StringTable_GetAsset": keep_asset,
                "Scr_GetConstString": lambda mu: S["rnd"].randrange(len(WORDS) + 1)}),
    auto("Scr_TableLookupFindCoreAsset", "b", setup=vm(), seeds=200,
         fakes={"StringTable_FindCoreAssetIndex": lambda mu: S["rnd"].choice((0, 3, 16, 17, 17))}),
    script("Scr_TableLookupRowNum"),
    script("Scr_TableLookupColumnForRow"),
    script("Scr_TableLookup"),
    script("Scr_TableLookupIString"),
]
