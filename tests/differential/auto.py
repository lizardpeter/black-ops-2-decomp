"""Differential cases whose inputs come from the original function itself.

    CASES = [auto("GScr_SetClientNameMode"), auto("ClientScr_SetForceSpectatorClient", "p"), ...]

For small functions: ones that check arguments and globals, call a few others, and store a result. auto() reads the
original's code in the Store build under test (tests/differential/store_globals.py) and builds the case:

- every function it calls directly is replaced, for both runs, by one that returns a value made up for that input
  (the same in both runs) and is observed with its arguments, so the calls, their order and what they are given are
  compared. How many arguments, and of which kind, comes from the callee's decorated name in records/names.tsv, or
  from `calls` ({"name": "ret:args"}, letters as below) for one that has none;
- every global it reads is filled with made-up values, and so is a region of memory that pointers point into, so that
  a pointer followed from any of them reaches more of the same. All of it is compared after the call;
- the made-up integers are mostly small ones and the constants the function itself compares with, one below and one
  above, so that both sides of its branches are taken. `run.py --coverage` lists the branches the inputs miss: a case
  that misses one needs `seeds`, `args` or `setup`, or a case written by hand.

args: one letter per argument: i int, u small non-negative int, b bool, f float, q 64-bit integer, p pointer to made-up
memory, s string (from `strings`), e scr_entref_t (what a script command is called on), 0 zero;
in `calls` also a, a netadr_t passed by value. ret: the return type (harness.Machine.call), read from the name when it has
one. keep: names of callees to run for real. builds: only for these (a test with one build's addresses in it). pointers: the
share of made-up memory that is pointers (more for a function that follows several). setup(w, rnd) runs last and can place what a case needs.
"""
import random
import re
import struct

import capstone
from capstone import x86_const as X

import store_globals
import symbols
from harness import OBJECTS, Image, original_exe

POOL, POOL_SIZE = OBJECTS + 0x40000, 0x20000  # where made-up pointers point; objects up to half of it are in bounds
# callees the Store compiled for one value of an argument: what is in its register means nothing
UNREAD = {"Scr_GetConstIString": {0}}
ENDS = ("Sys_Error", "Com_Error")
_images = {}
_md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
_md.detail = True
RET = {"void": "x", "bool": "b", "float": "f", "double": "d", "char": "b", "uchar": "b", "short": "h", "ushort": "h",
       "int": "i", "uint": "i", "int64": "q", "uint64": "q", "cstr": "s"}


def _image(build):
    if build not in _images:
        img = Image(original_exe(build))
        img.mapped = bytes(img.pe.get_memory_mapped_image())
        img.ranges = [(img.base + s.VirtualAddress, img.base + s.VirtualAddress + s.Misc_VirtualSize,
                       s.Name.rstrip(b"\0").decode()) for s in img.pe.sections]
        _images[build] = img
    return _images[build]


def _section(img, va):
    return next((n for lo, hi, n in img.ranges if lo <= va < hi), None)


def prototype(symbol):
    """(ret, args) letters of a decorated free function or static member: `?f@@YAHPEAD_N@Z` -> ("i", "qb"); None when
    it isn't one. h is a 16-bit result, s a C string, v one that isn't read, . the start of variable arguments."""
    m = re.match(r"\?.*?@@(?:Y|S)A(.*)Z$", symbol)
    if not m:
        return None
    s, out, seen = m[1], [], []

    def one(s):
        """(letter, rest)"""
        c = s[0]
        if c.isdigit():
            return "q", s[1:]  # inside a function pointer's type: which one doesn't matter
        if c == "?":
            return one(s[2:])  # ?A: the cv-qualifiers of a returned value
        if c in "PQRSA":  # a pointer or a reference
            rest = re.sub(r"^[PQRSA]E?I?[ABCD]?", "", s, count=1)
            if re.match(r"P(E?I?)BD", s):
                return "s", re.sub(r"^PE?I?BD", "", s)
            if re.match(r"[PQRSA]E?I?[ABCD]?6", s):  # to a function: its own type list up to the closing Z
                body = re.sub(r"^[PQRSA]E?6[A-Z]", "", s)
                while not body.startswith("Z"):
                    if body[0] in "X@":
                        body = body[1:]
                    else:
                        body = one(body)[1]
                return "q", body[1:]
            if rest.startswith("Y"):  # an array: Y, dimension count, dimensions
                rest = re.sub(r"^Y\d(?:\d|[A-P]+@)(?:\$\$C[ABCD])?", "", rest)
            return "q", one(rest)[1]
        if s.startswith("Unetadr_t@@"):  # an address by value: a pointer to the caller's copy, compared by content
            return "a", _name(s[1:])
        if c in "UVT":  # struct, class, union by name: by value, one that fits a register
            return "e" if s.startswith("Uscr_entref_t@@") else "i" if s.startswith("TWeapon@@") else "q", _name(s[1:])
        if c == "W":
            return "i", _name(s[2:])
        if c == "_":
            return {"N": "b", "J": "q", "K": "q", "W": "h"}.get(s[1], "i"), s[2:]
        return {"X": "v", "D": "b", "C": "b", "E": "b", "F": "h", "G": "h", "H": "i", "I": "i", "J": "i", "K": "i",
                "M": "f", "N": "d", "O": "d", "Z": "."}[c], s[1:]

    def _name(s):
        while not s.startswith("@"):
            if s[0].isdigit():
                s = s[1:]
            elif s.startswith("?$"):
                return s[s.index("@@") + 2:]
            else:
                s = s[s.index("@") + 1:]
        return s[1:]
    ret, s = one(s)
    while s and s != "@":
        if s[0] == "X":
            break
        if s[0] == "Z":
            out.append(".")
            break
        if s[0].isdigit():  # the type of an earlier argument that took more than one letter
            out.append(seen[int(s[0])])
            s = s[1:]
            continue
        letter, rest = one(s)
        if len(s) - len(rest) > 1:
            seen.append(letter)
        out.append(letter)
        s = rest
    return ret, "".join(out)


class Code:
    """What a function refers to, following its code from the entry (jumps out of it are calls)."""

    def __init__(self, img, va, size):
        self.calls, self.reads, self.writes, self.areas = [], {}, {}, []
        self.values, self.imports, offsets = set(), [], set()
        code, done, todo = img.mapped[va - img.base:va - img.base + size], set(), [va]
        end = va + size
        while todo:
            a = todo.pop()
            while va <= a < end and a not in done:
                done.add(a)
                ins = next(_md.disasm(code[a - va:a - va + 16], a), None)
                if ins is None:
                    break
                groups, nxt = set(ins.groups), a + ins.size
                jump, call = capstone.CS_GRP_JUMP in groups, capstone.CS_GRP_CALL in groups
                for i, op in enumerate(ins.operands):
                    if op.type == X.X86_OP_IMM and not jump and not call:
                        self.values.add(op.imm)
                    if op.type == X.X86_OP_MEM and op.mem.base == X.X86_REG_RIP:
                        t, where = nxt + op.mem.disp, _section(img, nxt + op.mem.disp)
                        if call or jump:
                            self.imports.append(t)
                        elif ins.mnemonic == "lea" and where not in (None, ".rdata", ".text"):
                            self.areas.append(t)
                        elif where and where != ".rdata" and where != ".text":
                            self.reads[t] = max(self.reads.get(t, 0), op.size)
                    elif op.type == X.X86_OP_MEM and 0x100 <= op.mem.disp < 0x1000000 and op.mem.index and \
                            _section(img, img.base + op.mem.disp) in (None, ".text"):
                        offsets.add(op.mem.disp & ~7)  # an array inside a structure lea gave the address of
                    elif op.type == X.X86_OP_MEM and op.mem.disp >= 0x1000 and op.mem.base != X.X86_REG_RSP and \
                            _section(img, img.base + op.mem.disp) not in (None, ".text", ".rdata"):
                        self.areas.append(img.base + op.mem.disp)  # an array indexed off the image base
                if (jump or call) and ins.operands and ins.operands[0].type == X.X86_OP_IMM:
                    t = ins.operands[0].imm
                    if call or not va <= t < end:
                        if t not in self.calls:
                            self.calls.append(t)
                    else:
                        todo.append(t)
                if ins.mnemonic == "mov" and ins.operands[1].type == X.X86_OP_MEM and ins.operands[1].mem.scale == 4 \
                        and _section(img, img.base + ins.operands[1].mem.disp) == ".text":
                    # a switch's table of targets, from the image base; it ends where they stop being in the function
                    t = ins.operands[1].mem.disp
                    while va <= img.base + (to := struct.unpack_from("<I", img.mapped, t)[0]) < end:
                        todo.append(img.base + to)
                        t += 4
                if ins.mnemonic in ("jmp", "int3", "ud2") or capstone.CS_GRP_RET in groups:
                    break
                a = nxt
        self.areas += [a + o for a in self.areas for o in offsets if _section(img, a + o) == _section(img, a)]


def auto(name, args=None, ret=None, calls=None, keep=(), seeds=64, strings=("", "none", "axis", "allies", "default"),
         setup=None, values=(), fakes=None, observe=None, imports=None, area=0x400, ranges=None, pointers=0.35, builds=None):
    build = store_globals.store_build()
    if builds and build not in builds:
        return {"name": name, "ret": ret or "void", "builds": list(builds), "inputs": []}
    hit = symbols.resolve(build, name)
    case = {"name": name, "ret": ret or "void", "builds": [build], "inputs": []}
    if hit is None:
        return case  # not identified in this build: the run lists it as untested
    img, va = _image(build), hit[0]
    decorated = next((s for s, (v, k) in symbols.table(build).items() if v == va and s.startswith("?")), None)
    proto = prototype(decorated) if decorated else None
    if args is None:
        args = "".join({"q": "p", "h": "i", "s": "s", "a": "p"}.get(c, c) for c in proto[1]) if proto else ""
    if ret is None:
        ret = {"v": "void", "b": "bool", "h": "short", "i": "int", "q": "uint64", "s": "uint64", "f": "float"}[proto[0]] if proto \
            else "void"
    case["ret"] = ret
    names, places = {}, {}
    for s, (v, k) in symbols.table(build).items():
        if k == "function":
            names.setdefault(v, []).append(s)
            places.setdefault(symbols.scoped_name(s), set()).add(v)
    reviewed = symbols.reviewed(build)  # where the matcher has another name for the address, the reviewed one counts
    names = {v: sorted(ss, key=lambda s: s not in reviewed) for v, ss in names.items()}
    overloads = {n: len(vs) for n, vs in places.items()}
    pdata = {img.base + e.struct.BeginAddress: img.base + e.struct.EndAddress for e in _exceptions(img)}
    end = pdata.get(va)
    while end in pdata and _chained(img, end):
        end = pdata[end]
    if end is None:  # a leaf without unwind data: up to the padding, or the next function
        k = va - img.base
        # (a lone CC is part of an instruction)
        while img.mapped[k:(k | 15) + 1].strip(b"\xcc") and (k == va - img.base or img.base + k not in names):
            k += 1
        end = img.base + k
    code = Code(img, va, end - va)

    state = {}
    interesting = sorted({v + d for v in code.values | set(values) for d in (-1, 0, 1) if abs(v) < 1 << 31}
                         | {-1, 0, 1, 2, 3})

    constants = sorted({v for v in code.values | set(values) if abs(v) < 1 << 31} | {0, 1, 2})

    def number(rnd):
        r = rnd.random()
        return rnd.choice(constants) if r < 0.4 else rnd.choice(interesting) if r < 0.6 else rnd.randrange(0, 12) if r < 0.9 else rnd.randrange(1 << 31)

    def pointer(rnd):
        return POOL + 8 * rnd.randrange(POOL_SIZE // 32)

    def qword(rnd):
        r = rnd.random()
        if r < pointers:
            return pointer(rnd)
        if r < pointers + 0.15:
            return 0
        if r < pointers + 0.3:
            return struct.unpack("<Q", struct.pack("<ff", *(rnd.choice((0.0, 1.0, -1.0, 0.5, rnd.uniform(-200, 200)))
                                                            for _ in "xy")))[0]
        return (number(rnd) & 0xFFFFFFFF) | (number(rnd) & 0xFFFFFFFF) << 32

    def value(rnd, kind):
        if kind == "q":
            return pointer(rnd) if rnd.random() < 0.8 else 0
        if kind == "f":
            return float(rnd.choice((0.0, 1.0, -1.0, 0.5, 100.0, round(rnd.uniform(-500, 500), 2))))
        if kind == "b":
            return rnd.randrange(2)
        if kind == "s":
            return state["strings"][rnd.randrange(len(state["strings"]))]
        return number(rnd) & (0xFFFF if kind == "h" else 0xFFFFFFFF)

    def stop(mu):
        state["machine"].end_call()  # it never returns: both runs end here

    def fake(kind):
        # run at each call, in order: both runs draw the same values
        return lambda mu: None if kind in ("v", "x") else value(state["calls"], kind)

    case["fakes"], case["observe"] = {}, {}
    spec = dict(calls or {})
    for t in code.calls:
        known = names.get(t)
        if known is None and img.mapped[t - img.base] == 0xE9:  # the linker's jump to a function: what it jumps to
            known = names.get(t + 5 + struct.unpack_from("<i", img.mapped, t - img.base + 1)[0])
        if known is None and img.mapped[t - img.base:t - img.base + 2] == b"\xff\x25":
            continue  # the linker's jump to an import (memset, strchr): the harness models those
        if known is None:
            raise SystemExit(f"auto({name}): calls {t:X}, not named in {build} (records/names.tsv)")
        # identical functions the linker folded share an address: `calls` and `keep` choose by any of its names
        scoped = next((n for n in map(symbols.scoped_name, known) if n in spec or n in keep), symbols.scoped_name(known[0]))
        if scoped in keep:
            continue
        if scoped in spec:
            r, a = spec.pop(scoped).split(":")
        else:
            p = next((prototype(s) for s in known if prototype(s)), None)
            if p is None:
                raise SystemExit(f"auto({name}): what {scoped} takes isn't in its name: calls={{'{scoped}': 'ret:args'}}")
            # a printf-like function: the text its format makes of the arguments after it
            r, a = p[0], re.sub(r"[sq]\.$", "t", p[1]).rstrip(".")
        # by its plain name, which also catches the reconstruction's copy, unless it has overloads
        key = scoped if overloads[scoped] == 1 else re.sub(r"(?<=[PQRSA])(?<!@@S)(?=[ABCD][A-Z_?])", "E", known[0]) \
            if "PE" not in known[0] and "AE" not in known[0] else known[0]
        case["fakes"][key] = stop if scoped in ENDS else fake(r)
        a = "".join("x" if i in UNREAD.get(scoped, ()) else c for i, c in enumerate(a))
        case["observe"][key] = a.replace("e", "q").replace("h", "i")
    if spec:
        raise SystemExit(f"auto({name}): doesn't call {', '.join(spec)}")
    case["fakes"].update(fakes or {})
    case["observe"].update(observe or {})
    if imports:
        case["imports"] = imports

    def make(seed):
        def run(w):
            rnd = random.Random(f"{name} {seed}")
            state["machine"] = w.m
            state["calls"] = random.Random(f"{name} {seed} calls")
            state["strings"] = [0 if s is None else w.cstr(s) for s in strings]
            w.write(POOL, b"".join(struct.pack("<Q", qword(rnd)) for _ in range(0x2000 // 8)) * (POOL_SIZE // 0x2000))
            for t in code.areas:
                w.write(t, b"".join(struct.pack("<Q", qword(rnd)) for _ in range(area // 8)))
            for t, n in sorted(code.reads.items()):
                v = value(rnd, "q") if n == 8 else number(rnd) if rnd.random() < 0.8 else \
                    struct.unpack("<I", struct.pack("<f", rnd.uniform(-10, 10)))[0]
                w.write(t, struct.pack("<Q", v & 0xFFFFFFFFFFFFFFFF)[:min(n, 8)] + b"\0" * max(0, n - 8))
            if setup:
                setup(w, rnd)
        # arguments don't depend on what setup allocates: strings are placed first, in order
        rnd = random.Random(f"{name} {seed} args")
        out = []
        for i, c in enumerate(args):
            lo_hi = (ranges or {}).get(i)
            if lo_hi and c in "iu":
                out.append(rnd.randrange(lo_hi[0], lo_hi[1] + 1))
            elif c == "f":
                out.append(("f", value(rnd, "f")))
            elif c == "p":
                out.append(("q", pointer(rnd)))
            elif c == "q":
                out.append(("q", value(rnd, "q")))
            elif c == "s":
                text = rnd.choice(strings)
                out.append(0 if text is None else text.encode() + b"\0")
            elif c == "b":
                out.append(rnd.randrange(2))
            elif c == "u":
                out.append(abs(number(rnd)) % 0x7FFFFFFF)
            elif c == "e":
                kind = rnd.choice((0, 0, 0, 0, 1, 2))
                out.append(("q", kind << 16 | rnd.randrange(4)))
            elif c == "0":
                out.append(0)
            else:
                out.append(number(rnd))
        return {"args": out, "setup": run}
    case["inputs"] = [make(s) for s in range(seeds)]
    return case


def _exceptions(img):
    if not hasattr(img, "exceptions"):
        import pefile
        if not hasattr(img.pe, "DIRECTORY_ENTRY_EXCEPTION"):
            img.pe.parse_data_directories([pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXCEPTION"]])
        img.exceptions = img.pe.DIRECTORY_ENTRY_EXCEPTION
        img.unwind = {img.base + e.struct.BeginAddress: e.struct.UnwindData for e in img.exceptions}
    return img.exceptions


def _chained(img, va):
    return img.mapped[img.unwind[va]] >> 3 & 4
