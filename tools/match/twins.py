#!/usr/bin/env python3
"""Pair the Store builds' functions that are the same code, and prove a reconstruction carries over to its twin.

    python3 tools/match/twins.py --build t6zm_msstore [originals-dir] --names     # propose records/names.tsv rows
    python3 tools/match/twins.py --build t6zm_msstore [originals-dir]             # prove; build/<build>/twin-results.tsv
    ... --check-records      # and fail if records/functions.tsv claims `matches` by this proof for one that fails it

The three Store executables were compiled from one source tree by one compiler, so most engine functions are the same
instructions in each, apart from the addresses they refer to. A function is a **twin** when its instructions are equal
byte for byte once those addresses are masked, and that masked body exists once in both executables. Position is never
used. What the masked addresses refer to is then paired operand by operand, which places the callees and globals too.

A reconstruction that passes its tests against Store MP carries over to the twin when all of these hold:

1. the two originals are twins (above), or are paired by their callers and equal under the mask;
2. every address the function refers to corresponds: a constant or string has the same contents; a function or variable
   is the same symbol in records/names.tsv of both builds, at the same offset inside it; and the pairing is one-to-one
   over every twin in the two executables;
3. the reconstruction is the same too: the code compiled for each build is identical, and every symbol the
   function uses that Store MP identifies is identified in this build.

Then both originals do the same thing to the same symbols, and so do both reconstructions, so the result Store MP's
tests established holds here. A function with a branch for this build fails 3 and needs tests of its own.
"""
import argparse
import bisect
import collections
import csv
import functools
import hashlib
import re
import struct
import subprocess
import sys
from pathlib import Path

import capstone
import pefile
from capstone import x86_const as X

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import symbols  # noqa: E402
from build_recon import SLOT_PREFIX  # noqa: E402

REFERENCE = "t6mp_msstore"
BASE = 0x140000000
MATCHED = {"matches", "integrated"}
PROOF = "tools/match/twins.py"  # how a records/functions.tsv note cites this proof
MIN_LITERAL = 12                # a shorter unmasked body is no evidence by itself
_md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
_md.detail = True

Ref = collections.namedtuple("Ref", "offset kind target size")  # kind: code, data, image (disp32 off the image base)


class Exe:
    def __init__(self, path):
        pe = pefile.PE(str(path), fast_load=True)
        pe.parse_data_directories([pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXCEPTION"]])
        self.image = pe.get_memory_mapped_image()
        self.sections = [(s.Name.rstrip(b"\0").decode(), s.VirtualAddress, s.VirtualAddress + s.Misc_VirtualSize)
                         for s in pe.sections]
        _, self.lo, self.hi = next(s for s in self.sections if s[0] == ".text")
        self.text = bytes(self.image[self.lo:self.hi])
        self.pdata, last = {}, None
        for e in sorted(pe.DIRECTORY_ENTRY_EXCEPTION, key=lambda e: e.struct.BeginAddress):
            lo, hi = e.struct.BeginAddress, e.struct.EndAddress
            if last is not None and self.image[e.struct.UnwindData] >> 3 & 4 and lo == last + self.pdata[last]:
                self.pdata[last] = hi - last  # UNW_FLAG_CHAININFO: the next piece of the same function
            else:
                self.pdata[lo], last = hi - lo, lo
        pe.parse_data_directories([pefile.DIRECTORY_ENTRY[f"IMAGE_DIRECTORY_ENTRY_{d}"] for d in
                                   ("IMPORT", "LOAD_CONFIG", "TLS")])
        self.imports = {i.address - BASE: (d.dll.lower(), i.name or i.ordinal)
                        for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports}
        # what the compiler puts in functions itself, where the PE headers say it is: the image base, the stack check's
        # cookie, the module's TLS index, and the two indirect-call checks
        config = pe.DIRECTORY_ENTRY_LOAD_CONFIG.struct
        self.fixed = [0] + [va - BASE for va in (
            config.SecurityCookie, pe.DIRECTORY_ENTRY_TLS.struct.AddressOfIndex, config.GuardCFCheckFunctionPointer,
            config.GuardCFDispatchFunctionPointer)]
        self._parsed = {}

    def section(self, rva):
        return next((n for n, lo, hi in self.sections if lo <= rva < hi), None)

    def parse(self, rva, size):
        """(code, masked offsets, refs, whether every byte decoded)"""
        key = rva, size
        if key not in self._parsed:
            code, mask, refs, end = bytes(self.image[rva:rva + size]), set(), [], 0
            for i in _md.disasm(code, rva):
                at, end = i.address - rva, i.address - rva + i.size
                branch = capstone.CS_GRP_CALL in i.groups or capstone.CS_GRP_JUMP in i.groups
                if branch and i.operands and i.operands[0].type == X.X86_OP_IMM:
                    target = i.operands[0].imm
                    if not rva <= target < rva + size:
                        if i.imm_size != 4:
                            break  # a short jump out of the function: not a whole function
                        off = at + i.imm_offset
                        mask |= set(range(off, off + 4))
                        refs.append(Ref(off, "code", target, 0))
                    continue
                for op in i.operands:
                    if op.type != X.X86_OP_MEM:
                        continue
                    off = at + i.disp_offset
                    if op.mem.base == X.X86_REG_RIP:
                        mask |= set(range(off, off + 4))
                        refs.append(Ref(off, "data", i.address + i.size + op.mem.disp,
                                        0 if i.mnemonic == "lea" else op.size))
                    elif i.disp_size == 4 and self.section(op.mem.disp) and op.mem.disp >= self.lo and \
                            op.mem.base not in (X.X86_REG_RSP, X.X86_REG_RBP):
                        refs.append(Ref(off, "image", op.mem.disp, op.size))
            self._parsed[key] = code, mask, refs, end == size
        return self._parsed[key]

    def masked(self, rva, size):
        code, mask, refs, whole = self.parse(rva, size)
        if not whole:
            return None
        out = bytearray(code)
        for r in refs:
            out[r.offset:r.offset + 4] = b"\0\0\0\0"
        for k in mask:
            out[k] = 0
        return bytes(out), tuple((r.offset, r.kind, r.size) for r in refs)

    def find(self, body, refs):
        """Every place in .text a function could start whose bytes equal body outside the references."""
        holes = {k for off, _, _ in refs for k in range(off, off + 4)}
        best, start = (0, 0), 0
        for k in range(len(body) + 1):
            if k == len(body) or k in holes:
                if k - start > best[1] - best[0]:
                    best = start, k
                start = k + 1
        if best[1] - best[0] < 4:
            return []
        out, p = [], self.text.find(body[best[0]:best[1]])
        while p >= 0:
            s = p - best[0]
            if s >= 0 and s + len(body) <= len(self.text) and \
                    (s + self.lo in self.pdata or s % 16 == 0 and self.text[s - 1:s] in (b"\xCC", b"\xC3")) and \
                    all(k in holes or self.text[s + k] == body[k] for k in range(len(body))):
                out.append(s + self.lo)
            p = self.text.find(body[best[0]:best[1]], p + 1)
        return out


def read(path):
    with open(path, newline="") as f:
        return list(csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE))


class Pairing:
    """The address correspondence of two Store executables."""

    def __init__(self, build, originals):
        self.build, self.mp, self.other = build, Exe(originals / f"{REFERENCE}.exe"), Exe(originals / f"{build}.exe")
        self.records = [r for r in read(ROOT / "records" / "functions.tsv")
                        if r["build"] == REFERENCE and r["status"] in MATCHED]
        starts = {int(r["va"], 16) - BASE for r in read(ROOT / "analysis" / REFERENCE / "functions.tsv")}
        starts |= set(self.mp.pdata) | {int(r["va"], 16) - BASE for r in self.records}
        self.starts = sorted(starts)
        self.pairs = {}                             # reference rva -> other rva, of functions
        self.how = {}
        self.refs = collections.defaultdict(collections.Counter)  # referenced rva -> {other rva: functions}
        self.back = collections.defaultdict(collections.Counter)
        self.by = {}                                # referenced rva -> one function that pairs it
        self._pair_pdata()
        self._pair_records()
        self.targets = sorted(self.refs)

    def size(self, rva):
        if rva in self.mp.pdata:
            return self.mp.pdata[rva]
        i = bisect.bisect_right(self.starts, rva)
        end = self.starts[i] if i < len(self.starts) else self.mp.hi
        while end > rva and self.mp.image[end - 1] == 0xCC:
            end -= 1
        return end - rva

    def _add(self, a, b, how):
        if a in self.pairs:
            return
        self.pairs[a], self.how[a] = b, how
        n = self.size(a)
        for r, s in zip(self.mp.parse(a, n)[2], self.other.parse(b, n)[2]):
            self.refs[r.target][s.target] += 1
            self.back[s.target][r.target] += 1
            self.by.setdefault((r.target, s.target), a)

    def _pair_pdata(self):
        """Unwind-table functions whose masked body exists once in each executable."""
        tables = []
        for exe in (self.mp, self.other):
            t = collections.defaultdict(list)
            for rva, n in exe.pdata.items():
                m = exe.masked(rva, n)
                if m and n - 4 * len(m[1]) >= MIN_LITERAL:
                    t[hashlib.sha256(repr(m[1]).encode() + m[0]).digest()].append(rva)
            tables.append(t)
        for key, a in tables[0].items():
            b = tables[1].get(key, [])
            if len(a) == len(b) == 1:
                self._add(a[0], b[0], "unique")

    def unique_pair(self, a):
        n = self.size(a)
        m = self.mp.masked(a, n)
        if not m or n - 4 * len(m[1]) < MIN_LITERAL or self.mp.find(*m) != [a]:
            return None
        hit = self.other.find(*m)
        return hit[0] if len(hit) == 1 and self.same(a, hit[0]) else None

    def same(self, a, b):
        n = self.size(a)
        m = self.mp.masked(a, n)
        return m is not None and m == self.other.masked(b, n)

    def ref(self, a):
        """The one address the other build's twins refer to where Store MP's refer to a."""
        hits = self.refs.get(a)
        if not hits or len(hits) != 1:
            return None
        b = next(iter(hits))
        return b if len(self.back[b]) == 1 else None

    def _pair_records(self):
        """The reconstructed functions the unwind table doesn't settle: small leaves, and bodies that repeat."""
        todo, grew = [int(r["va"], 16) - BASE for r in self.records], True
        while grew:
            grew = False
            for a in todo:
                if a in self.pairs:
                    continue
                b, how = self.unique_pair(a), "unique"
                if b is None:
                    b, how = self.ref(a), "caller"
                    if b is None or not self.same(a, b):
                        continue
                self._add(a, b, how)
                grew = True


def symbol_tables(build):
    return tuple({s: va - BASE for s, (va, _) in symbols.table(b).items()} for b in (REFERENCE, build))


@functools.lru_cache(maxsize=None)
def resolve(build, symbol):
    """The rva the reconstruction's link gives a symbol (tools/symbols.py), or None."""
    hit = symbols.resolve(build, symbol)
    return hit and hit[0] - BASE


def string_at(exe, rva):
    if exe.section(rva) != ".rdata":
        return None
    end = exe.image.find(b"\0", rva, rva + 4096)
    s = exe.image[rva:end]
    # (a console message starts with its channel, a control character)
    return bytes(s) if end >= 0 and all(32 <= c or c in b"\t\r\n" for c in s[1:]) else None


def same_data(p, a, b, n):
    """n bytes of constants are equal, a table's pointers going to the same functions and strings."""
    x, y = bytes(p.mp.image[a:a + n]), bytes(p.other.image[b:b + n])
    if x == y:
        return True
    if a % 8 or b % 8 or n % 8:
        return False
    for u, v in zip(struct.unpack(f"<{n // 8}Q", x), struct.unpack(f"<{n // 8}Q", y)):
        if u != v:
            u, v = u - BASE, v - BASE
            if u < 0 or v < 0 or p.mp.section(u) is None or p.mp.section(u) != p.other.section(v):
                return False
            text = string_at(p.mp, u)
            if p.pairs.get(u) != v and p.ref(u) != v and (text is None or text != string_at(p.other, v)) and not (
                    p.mp.section(u) == ".text" and p.same(u, v) and not p.mp.parse(u, p.size(u))[2]):
                return False
    return True


def check_original(p, a, ours, theirs, at, order, used, chain=()):
    """None when the function's references correspond, else the reason they don't. used: {rva: other rva} of the
    symbols the reconstruction uses: it reaches a field from the variable it knows, whatever is named nearer."""
    b, n = p.pairs[a] if a in p.pairs else p.ref(a), p.size(a)
    for v, w in used.items():  # the symbols recorded for this build are where the twins say they are
        if v in p.mp.imports:
            continue
        if p.pairs.get(v, w) != w or p.refs.get(v) and w not in p.refs[v]:
            return f"{at[v][0] if v in at else f'{BASE + v:X}'} isn't at {BASE + w:X}"
    for r, s in zip(p.mp.parse(a, n)[2], p.other.parse(b, n)[2]):
        if r.kind == "image" and r.target == s.target:
            continue  # a field's offset in a large structure, the same in both
        if r.kind == "image":  # a jump table, or an array indexed off the image base
            inside = p.mp.lo <= r.target < p.mp.hi
            if inside:
                k = 0
                while True:
                    x, y = (struct.unpack_from("<I", e.image, q + 4 * k)[0] for e, q in
                            ((p.mp, r.target), (p.other, s.target)))
                    if not a <= x < a + n:
                        break
                    if x - a != y - b:
                        return f"jump table {BASE + r.target:X} differs"
                    k += 1
                if k:
                    continue
                if p.mp.image[r.target:r.target + 32] == p.other.image[s.target:s.target + 32] and r.size == 1:
                    continue  # the byte index table before a jump table
        if r.kind == "data" and (r.target, s.target) in zip(p.mp.fixed, p.other.fixed):
            continue
        if r.target in p.mp.imports:
            if p.mp.imports[r.target] == p.other.imports.get(s.target):
                continue
            return f"imports {p.mp.imports[r.target]}, not {p.other.imports.get(s.target)}"
        if r.kind == "data" and p.mp.section(r.target) == ".rdata" and p.other.section(s.target) == ".rdata":
            if r.size:  # a constant read here: its value is part of the function
                if same_data(p, r.target, s.target, r.size):
                    continue
                return f"the constant {BASE + r.target:X} differs"
            text = string_at(p.mp, r.target)
            if text is not None and text == string_at(p.other, s.target):
                continue
            if r.target not in at:  # an unnamed one passed on (a GUID, a vector): all of it, up to the next
                i = bisect.bisect_right(p.targets, r.target)
                k = min(p.targets[i] if i < len(p.targets) else 0, r.target + 4096) - r.target
                if k >= 4 and same_data(p, r.target, s.target, k):
                    continue
                return f"the constant {BASE + r.target:X} differs, or isn't seen to end"
        if p.ref(r.target) != s.target:
            return f"{BASE + r.target:X} is not paired one-to-one"
        names = at.get(r.target, ())
        here = {resolve(p.build, x) for x in names} - {None}
        if s.target in here:
            continue
        if here:
            return f"{names[0]} is {BASE + min(here):X}, not {BASE + s.target:X}"
        if r.kind == "code":
            if names:
                return f"calls {names[0]}, not identified here"
            if p.pairs.get(r.target) == s.target or r.target not in chain and p.same(r.target, s.target) and \
                    check_original(p, r.target, ours, theirs, at, order, used, chain + (a,)) is None:
                continue  # neither build names it, and it is the same code (an import's jump, a compiler helper)
            return f"calls {BASE + r.target:X}, unnamed and not a twin"
        i = bisect.bisect_right(order, r.target) - 1  # a field: the same offset into the same variable
        if any(0 <= r.target - v < 0x400000 and s.target - w == r.target - v for v, w in used.items()):
            continue
        near = [x for x in at[order[i]] if x in theirs] if i >= 0 else []
        if near and s.target - theirs[near[0]] == r.target - order[i]:
            continue
        return f"{BASE + r.target:X} ({at[order[i]][0]}+{r.target - order[i]:X}) is not identified here"
    return None


def object_functions(obj):
    """{symbol: (its code, the symbols it refers to)} of an object file. Branch addresses are left out of the code:
    what a branch reaches is named beside it."""
    code, uses, current = collections.defaultdict(list), collections.defaultdict(set), None
    text = subprocess.run(["llvm-objdump", "-dr", "--no-show-raw-insn", str(obj)], check=True, capture_output=True,
                          text=True).stdout
    for line in text.splitlines():
        if m := re.match(r"[0-9a-f]+ <(.+)>:$", line):
            current = m[1]
        elif current and (m := re.match(r"\s*[0-9a-f]+:\s+(.*)$", line)):
            body = re.sub(r"0x[0-9a-f]+ <", "<", m[1])
            code[current].append(body)
            if m := re.search(r"IMAGE_REL_AMD64_\w+\s+(\S+?)(?:[+-]0x[0-9a-f]+)?$", body):
                uses[current].add(m[1])
            elif (m := re.search(r"<([^>]+?)(?:\+0x[0-9a-f]+)?>$", body)) and m[1] != current:
                uses[current].add(m[1])  # a call inside the section needs no relocation
    return {f: (code[f], uses[f]) for f in code}


class Reconstruction:
    """The object files tools/build_recon.py compiled from src/ for Store MP and for the build."""

    # what the compiler makes up: strings and constants named by their contents, and its own helpers
    COMPILER = re.compile(r"\?\?_C@|__(real|xmm|ymm)@|_fltused$|__chkstk$|_tls_index$")

    def __init__(self, build, matched):
        self.build, self.matched = build, matched
        self.dirs = [ROOT / "build" / b / "obj" for b in (REFERENCE, build)]
        for d in self.dirs:
            if not d.is_dir():
                sys.exit(f"{d.relative_to(ROOT)}: run tools/build_recon.py for {REFERENCE} and {build} first")
        self.objects, self.defined = {}, {}
        files = [f for f in sorted(self.dirs[0].rglob("*.obj")) if f.relative_to(self.dirs[0]).parts[0] != "enhanced"]
        text = subprocess.run(["llvm-nm", "--defined-only", "--extern-only", "-A", *map(str, files)], check=True,
                              capture_output=True, text=True).stdout
        for line in text.splitlines():
            where, _, rest = line.rpartition(": ")
            self.defined.setdefault(rest.split()[-1], Path(where).relative_to(self.dirs[0]))
        # what each link gave the symbols src/ doesn't define, and the C library functions it adds (tools/recon)
        self.links = [{r["symbol"]: r["kind"] for r in read(d.parent / "hybrid.tsv") if r["kind"] != "tls-trap"}
                      for d in self.dirs]
        self.library = set(re.findall(r"^\s*\.globl\s+(\w+)", (ROOT / "tools" / "recon" / "crt_x64.s").read_text(), re.M))

    def load(self, obj):
        if obj not in self.objects:
            x, y = (d / obj for d in self.dirs)
            same = [f.read_bytes()[:4] + f.read_bytes()[8:] for f in (x, y)]  # but for the COFF header's timestamp
            self.objects[obj] = object_functions(x), object_functions(y), same[0] == same[1]
        return self.objects[obj]

    @functools.lru_cache(maxsize=None)
    def constants(self, obj):
        text = subprocess.run(["llvm-nm", "--defined-only", str(self.dirs[0] / obj)], check=True, capture_output=True,
                              text=True).stdout
        return {n for _, kind, n in (line.split(None, 2) for line in text.splitlines()) if kind in "rR"}

    def object_of(self, record, a):
        """The object file with the function's code; None when there is none."""
        if record["src"].startswith("include/"):
            # an inline function of a header: any object file that has a copy of it
            return next((o for n, o in self.defined.items() if resolve(REFERENCE, n) == a), None)
        return Path(record["src"]).relative_to("src").with_suffix(".obj")

    def check(self, record, a, b, used):
        """None when the function's source does the same in both builds, else why that isn't shown."""
        obj = self.object_of(record, a)
        if obj is None:
            return "no object file has a copy of it"
        if not all((d / obj).exists() for d in self.dirs):
            return f"{obj} is not built"
        mine = [f for f in self.load(obj)[0] if resolve(REFERENCE, f) == a]
        if not mine:
            return "its symbol is not in the object file"
        if any(resolve(self.build, f) != b for f in mine):
            return "not named here"
        # what it uses, through the functions of src/ this build links in place of an original (header helpers, and
        # functions this build only has inlined)
        todo, seen = [(obj, f) for f in mine], set(mine)
        while todo:
            obj, f = todo.pop()
            first, second, identical = self.load(obj)
            if f not in first:
                continue  # data the source file defines: part of the code that uses it
            if first[f][0] != second.get(f, (None,))[0]:
                return f"{f} compiles differently for this build"
            for u in {u.removeprefix(SLOT_PREFIX) for u in first[f][1]} - seen:
                seen.add(u)
                x, y = (links.get(u) for links in self.links)
                here, there = resolve(REFERENCE, u), resolve(self.build, u)
                if x and x.startswith("import") and x == y or u in self.library:
                    continue  # the same Windows function, by name
                if here is not None and there is not None:
                    used[here] = there
                elif here is not None and (u not in self.defined or here not in self.matched):
                    return f"uses {u}, not identified here"
                elif u in first:
                    todo.append((obj, u))
                elif u in self.defined:
                    todo.append((self.defined[u], u))
                elif u.startswith(".") or u in self.constants(obj):  # the object's own data
                    if not identical:
                        return f"{f} uses {u}, in an object file that differs for this build"
                elif not self.COMPILER.match(u):
                    return f"uses {u}, not identified in either build"
        return None


def propose(p, ours, theirs, at):
    """names.tsv rows for the twins and everything they refer to, where Store MP has a name and this build has none."""
    kinds = {(r["symbol"] or r["name"]): r for t in ("store-renderer-bindings.tsv", "names.tsv")
             for r in read(ROOT / "records" / t) if r["build"] == REFERENCE}
    # (a renderer binding can name one byte inside a variable: not where the next variable starts)
    order = sorted({int(r["va"], 16) - BASE for r in read(ROOT / "records" / "names.tsv") if r["build"] == REFERENCE})
    order = [v for v in order if v in at]
    fine = [v for v in at if v not in set(order)]
    taken = collections.defaultdict(set)
    for s, va in theirs.items():
        taken[va].add(s)
    rows, wrong = {}, []

    def row(s, b, method, evidence, confidence="high"):
        k = kinds.get(s)
        if k and k["evidence"].startswith("name made up"):
            evidence = "name made up: " + evidence
        if s in theirs:
            if theirs[s] != b:
                wrong.append((s, BASE + theirs[s], BASE + b, evidence))
            return
        if k and s not in rows:
            rows[s] = [p.build, f"{BASE + b:X}", k["kind"], k["name"], k["symbol"], k["source"], method, evidence, confidence]
    for a, b in sorted(p.pairs.items()):
        for s in at.get(a, ()):
            n = p.size(a)
            row(s, b, "structure" if p.how[a] == "unique" else "caller",
                f"Store MP {BASE + a:X}: the same {n} bytes apart from the addresses they refer to, "
                + ("found once in each executable" if p.how[a] == "unique" else "called where the twins' callers call it")
                + f" ({PROOF})")
    # a variable: every reference at or inside it, up to the next one, moved by one distance
    moved = collections.defaultdict(collections.Counter)
    for r in p.refs:
        i = bisect.bisect_right(order, r) - 1
        if i < 0 or p.ref(r) is None:
            continue
        v = order[i]
        if r == v or p.mp.section(v) in (".data",) and p.mp.section(r) == p.mp.section(v):
            moved[v][p.ref(r) - r + v] += 1
    for v in fine:
        if p.ref(v) is not None:
            moved[v][p.ref(v)] = 1
    for v, hits in sorted(moved.items()):
        if len(hits) != 1 and p.ref(v) is None:
            continue
        b = p.ref(v) if p.ref(v) is not None else next(iter(hits))
        exact = p.ref(v) is not None
        # Only what follows the variable was seen: it is in the variable, or in one Store MP hasn't named after it.
        # Zombies links its variables in Store MP's order, so either way the distance holds. The campaign doesn't: of
        # 38 placed so with other evidence to compare, 27 were wrong (r_autopriority: a crash in MainWndProc).
        if not exact and p.build != "t6zm_msstore":
            continue
        by = p.by.get((v, b)) if exact else None
        count = sum(p.refs[v].values()) if exact else hits[b]
        for s in at[v]:
            if s in kinds and kinds[s]["kind"] == "function" and not exact:
                continue
            row(s, b, "caller", f"Store MP {BASE + v:X}: {count} reference{'s' * (count != 1)} "
                + ("to it" if exact else "inside it, all the same distance apart,")
                + " in functions that are the same code in both builds"
                + (f" (e.g. {BASE + by:X})" if by else "") + f" ({PROOF})",
                # only fields are seen: where it starts is inferred from Store MP's layout
                "high" if exact else "medium")
    return rows, wrong


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("originals", nargs="?", type=Path, default=ROOT / "originals")
    ap.add_argument("--build", required=True, choices=["t6zm_msstore", "t6sp_msstore"])
    ap.add_argument("--names", action="store_true", help="write build/<build>/twin-names.tsv, names.tsv rows to review")
    ap.add_argument("--check-records", action="store_true")
    args = ap.parse_args()
    out = ROOT / "build" / args.build
    out.mkdir(parents=True, exist_ok=True)
    p = Pairing(args.build, args.originals)
    ours, theirs = symbol_tables(args.build)
    at = collections.defaultdict(list)
    for s, va in ours.items():
        at[va].append(s)
    order = sorted(at)
    print(f"{args.build}: {len(p.pairs)} twins of Store MP's {len(p.mp.pdata)} functions; {len(p.refs)} addresses they refer to, "
          f"{sum(p.ref(r) is not None for r in p.refs)} paired one-to-one")
    if args.names:
        rows, wrong = propose(p, ours, theirs, at)
        with open(out / "twin-names.tsv", "w") as f:
            f.writelines("\t".join(r) + "\n" for r in rows.values())
        print(f"{len(rows)} names proposed (build/{args.build}/twin-names.tsv); {len(wrong)} recorded names disagree")
        for s, had, now, why in wrong:
            print(f"  {s}: records {had:X}, twins {now:X} ({why})")
        return
    recon, results = Reconstruction(args.build, {int(r["va"], 16) - BASE for r in p.records}), {}
    for r in p.records:
        a = int(r["va"], 16) - BASE
        if a not in p.pairs:
            verdict, b = "not the same code", 0
        else:
            b = p.pairs[a] + BASE
            used = {}
            verdict = recon.check(r, a, b - BASE, used)
            verdict = check_original(p, a, ours, theirs, at, order, used) or verdict or "pass"
        results[r["va"]] = b, r, verdict
    with open(out / "twin-results.tsv", "w") as f:
        f.write("build\tva\treference_va\tsrc\tname\tresult\n")
        for va, (b, r, v) in sorted(results.items()):
            f.write(f"{args.build}\t{b:X}\t{va}\t{r['src']}\t{r['note'].split(' ')[0].rstrip(';')}\t{v}\n")
    passed = {f"{b:X}" for b, _, v in results.values() if v == "pass"}
    failed = 0
    if args.check_records:
        for r in read(ROOT / "records" / "functions.tsv"):
            if r["build"] == args.build and r["status"] in MATCHED and PROOF in r["note"] and r["va"] not in passed:
                print(f"FAIL records claim {r['status']} for {args.build}:{r['va']} by {PROOF}, which doesn't prove it")
                failed += 1
    print(f"{args.build}: {len(passed)} of {len(results)} reconstructed Store MP functions carry over")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
