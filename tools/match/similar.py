#!/usr/bin/env python3
"""Place Store MP names in the campaign (or Zombies) exe where the code is not the same, which twins.py can't.

    python3 tools/match/similar.py --build t6sp_msstore [originals-dir] SYMBOLS...   # names.tsv rows to review

- **Functions**: every candidate that refers to the same paired functions, strings and imports is compared instruction
  by instruction (mnemonic, operand kinds and field offsets, paired addresses). The best is proposed when it is at
  least MIN_RATIO alike and MARGIN ahead of the next.
- **Dvars**: the variable a dvar's registration is stored in, found by the name passed to the call, once in each exe.
- **Other data**: the operand at the same place in functions paired by twins.py or as above; every vote must agree.

Position in the exe is never used. Rows are printed, not written: read them against the code first.
"""
import argparse
import collections
import difflib
import math
import re
import struct
from pathlib import Path

import capstone
from capstone import x86_const as X

import twins

BASE, REFERENCE = twins.BASE, twins.REFERENCE
MIN_RATIO, MARGIN = 0.75, 0.12
MIN_VOTES = 2
_md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
_md.detail = True
_DVAR = re.compile(rb"[A-Za-z_][A-Za-z0-9_]{2,60}")


class Similar:
    def __init__(self, build, originals):
        self.p = p = twins.Pairing(build, originals)
        self.rows = {REFERENCE: {}, build: {}}
        for r in twins.read(twins.ROOT / "records" / "names.tsv"):
            if r["build"] in self.rows:
                self.rows[r["build"]].setdefault(r["symbol"], r)
        self.to = {a: p.ref(a) for a in list(p.refs) if p.ref(a) is not None}
        self.to.update(p.pairs)
        for s, r in self.rows[REFERENCE].items():
            if s in self.rows[build]:
                self.to[int(r["va"], 16) - BASE] = int(self.rows[build][s]["va"], 16) - BASE
        self.back = {b: a for a, b in self.to.items()}
        self.cache = {}
        self.index = collections.defaultdict(set)
        taken = set(p.pairs.values())
        for b in p.other.pdata:
            if b not in taken:
                for f in self.features(self.listing(p.other, b, False)):
                    self.index[f].add(b)

    def literal(self, exe, t):
        if t in exe.imports:
            return f"I:{exe.imports[t]}"
        if exe.section(t) == ".rdata":
            z = bytes(exe.image[t:t + 80]).split(b"\0")[0]
            if len(z) >= 4 and all(32 <= c < 127 for c in z):
                return "S:" + z.decode()
        return None

    def listing(self, exe, a, keep=True):
        """[(shape of the instruction, what it refers to by name, the address referred to)]"""
        key = exe is self.p.mp, a
        if key in self.cache:
            return self.cache[key]
        n = self.p.size(a) if exe is self.p.mp else exe.pdata.get(a, 0x40)
        out, known = [], self.to if exe is self.p.mp else self.back
        for i in _md.disasm(bytes(exe.image[a:a + n]), a):
            ops, ref = [], None
            branch = capstone.CS_GRP_CALL in i.groups or capstone.CS_GRP_JUMP in i.groups
            for o in i.operands:
                if o.type == X.X86_OP_IMM:
                    if branch and not a <= o.imm < a + n:
                        ref = o.imm
                    ops.append("branch" if branch else f"{o.imm:x}")
                elif o.type == X.X86_OP_MEM and o.mem.base == X.X86_REG_RIP:
                    ref = i.address + i.size + o.mem.disp
                    ops.append(f"@{o.size}")
                elif o.type == X.X86_OP_MEM and o.mem.base in (X.X86_REG_RSP, X.X86_REG_RBP):
                    ops.append(f"stack{o.size}")
                elif o.type == X.X86_OP_MEM:
                    ops.append(f"[{o.mem.disp:x}]{o.size}")
                else:
                    ops.append(f"r{o.size}")
            name = None
            if ref is not None:
                name = self.literal(exe, ref)
                if name is None and ref in known:
                    name = f"A:{ref if exe is self.p.mp else known[ref]:x}"
            out.append((i.mnemonic + " " + ",".join(ops), name, ref))
        if keep:
            self.cache[key] = out
        return out

    @staticmethod
    def features(listing):
        return {name for _, name, _ in listing if name}

    def function(self, a):
        """(the campaign's function, how alike, the next best)"""
        if a in self.to:
            return self.to[a], 1.0, 0.0
        ours, score = self.listing(self.p.mp, a), collections.Counter()
        for f in self.features(ours):
            for b in self.index.get(f, ()):
                score[b] += 1 / math.log(2 + len(self.index[f]))
        found = []
        for b, _ in score.most_common(25):
            theirs = self.listing(self.p.other, b)
            if max(len(ours), len(theirs)) < 6000:
                found.append((difflib.SequenceMatcher(None, [x[:2] for x in ours], [x[:2] for x in theirs], False).ratio(), b))
        found.sort(reverse=True)
        next_best = found[1][0] if len(found) > 1 else 0.0
        if found and found[0][0] >= MIN_RATIO and found[0][0] - next_best >= MARGIN:
            return found[0][1], found[0][0], next_best
        return None, found[0][0] if found else 0.0, next_best

    def data(self, wanted):
        """{reference address: (votes by address, functions that voted)}"""
        users = collections.defaultdict(set)
        for a, n in self.p.mp.pdata.items():
            if n < 20000:
                for _, _, ref in self.listing(self.p.mp, a, False):
                    if ref in wanted:
                        users[ref].add(a)
        found = {}
        for t in wanted:
            votes, by = collections.Counter(), set()
            for a in sorted(users[t], key=lambda f: abs(self.p.size(f) - 900))[:14]:
                b, _, _ = self.function(a)
                if b is None:
                    continue
                x, y = self.listing(self.p.mp, a), self.listing(self.p.other, b)
                for i, j, n in difflib.SequenceMatcher(None, [e[0] for e in x], [e[0] for e in y], False).get_matching_blocks():
                    for k in range(n):
                        if x[i + k][2] == t and y[j + k][2] is not None:
                            votes[y[j + k][2]] += 1
                            by.add(a)
            found[t] = votes, by
        return found

    @staticmethod
    def dvars(exe):
        """{dvar name: variables the result of a call given that name as its first argument is stored in}"""
        out, image = collections.defaultdict(set), bytes(exe.image)
        for m in re.finditer(rb"\x48\x8d\x0d", image[exe.lo:exe.hi]):
            at = exe.lo + m.start()
            t = at + 7 + struct.unpack_from("<i", image, at + 3)[0]
            if exe.section(t) != ".rdata":
                continue
            z = image[t:t + 64].split(b"\0")[0]
            if not _DVAR.fullmatch(z):
                continue
            calls = 0
            for i in _md.disasm(image[at + 7:at + 127], at + 7):
                if i.mnemonic == "call":
                    calls += 1
                    if calls > 1:
                        break
                elif (calls == 1 and i.mnemonic == "mov" and i.operands[0].type == X.X86_OP_MEM
                      and i.operands[0].mem.base == X.X86_REG_RIP and i.reg_name(i.operands[1].reg) == "rax"):
                    out[z.decode()].add(i.address + i.size + i.operands[0].mem.disp)
                    break
        return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", required=True, choices=["t6zm_msstore", "t6sp_msstore"])
    ap.add_argument("--originals", type=Path, default=twins.ROOT / "originals")
    ap.add_argument("symbols", nargs="+")
    args = ap.parse_args()
    s = Similar(args.build, args.originals)
    mp, other = s.rows[REFERENCE], s.rows[args.build]
    todo = [x for x in args.symbols if x in mp and x not in other]
    dvars = s.dvars(s.p.mp), s.dvars(s.p.other)
    named = {next(iter(v)): n for n, v in dvars[0].items() if len(v) == 1}

    def row(x, b, method, evidence, confidence):
        r = mp[x]
        print("\t".join((args.build, f"{b + BASE:X}", r["kind"], r["name"], x, r["source"], method, evidence, confidence)))

    data = {}
    for x in todo:
        a = int(mp[x]["va"], 16) - BASE
        if mp[x]["kind"] == "function":
            b, ratio, next_best = s.function(a)
            if b is not None:
                row(x, b, "structure", f"Store MP {mp[x]['va']}: {ratio:.0%} the same instructions and references, the next best "
                    f"candidate {next_best:.0%} (tools/match/similar.py)", "high" if ratio >= 0.9 else "medium")
        elif a in named and len(dvars[1].get(named[a], ())) == 1:
            row(x, next(iter(dvars[1][named[a]])), "string", f'Store MP {mp[x]["va"]}: where the dvar registered as "{named[a]}" is '
                "stored in both (tools/match/similar.py)", "high")
        else:
            data[a] = x
    for a, (votes, by) in s.data(data).items():
        if len(votes) == 1 and votes.total() >= MIN_VOTES:
            row(data[a], next(iter(votes)), "caller", f"Store MP {a + BASE:X}: {votes.total()} references to it at the same places in "
                f"{len(by)} paired function(s) (e.g. {min(by) + BASE:X}) (tools/match/similar.py)", "high" if len(by) > 1 else "medium")


if __name__ == "__main__":
    main()
