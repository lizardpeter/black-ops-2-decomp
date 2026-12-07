#!/usr/bin/env python3
"""The Xenon language (tools/ghidra/xenon/make_language.py) against Xenia's decoder and semantics.

    python3 tests/xenon/check_language.py <unpacked Xbox 360 client exe>   (CI: CoDMP_X360, fetched and unpacked)

Builds the language into a temporary copy of pypcode's PowerPC languages (pypcode wraps Ghidra's Sleigh), then:
  1. decoding: every word in the exe's .text that Xenia's table (make_language.INSTRUCTIONS with Xenia's format
     masks) decodes as VMX128 gives the same mnemonic and operands (registers from Xenia's field formulas);
  2. the same for 300 random encodings of each instruction, for those the exe doesn't use;
  3. every other word in .text decodes exactly as the stock PowerPC:BE:64:A2ALT-32addr does;
  4. semantics: the p-code of the instructions with real semantics, run by a small interpreter on random registers
     and memory, against models of Xenia's implementations (ppc_emit_altivec.cc). The opaque operations
     (CALLOTHER) give random results; the compares' CR6 update is checked against whatever they produced.
Fails on any difference.
"""
import collections
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

import pefile
import pypcode
from pypcode import OpCode as O

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "ghidra" / "xenon"))
import make_language as ml  # noqa: E402

TMP = Path(tempfile.mkdtemp())
LANGS = TMP / "languages"
shutil.copytree(Path(pypcode.__file__).parent / "processors" / "PowerPC" / "data" / "languages", LANGS)
ml_out = subprocess.run([sys.executable, str(ROOT / "tools/ghidra/xenon/make_language.py"), str(LANGS)],
                        check=True, capture_output=True, text=True).stdout
compiled = subprocess.run([str(Path(pypcode.__file__).parent / "bin" / "sleigh"), "xenon_be.slaspec"], cwd=LANGS,
                          capture_output=True, text=True)
if not (LANGS / "xenon_be.sla").exists() or "ERROR" in compiled.stdout + compiled.stderr:
    sys.exit("sleigh failed:\n" + compiled.stdout + compiled.stderr)
print(ml_out.splitlines()[-1])
# Ghidra's own (Java) sleigh compiler is stricter than pypcode's: constants of more than 8 bytes are an error there
wide = [line for line in (LANGS / "vmx128.sinc").read_text().splitlines()
        if __import__("re").search(r"\b(0x[0-9a-fA-F]+|\d+):(9|1[0-9]|[2-9][0-9])\b", line)]
if wide:
    sys.exit("constants wider than 8 bytes (Ghidra's sleigh rejects them):\n" + "\n".join(wide))
lang = pypcode.Arch("xenon", str(LANGS / "xenon.ldefs")).languages[0]
ctx = pypcode.Context(lang)
stock = pypcode.Context([l for a in pypcode.Arch.enumerate() for l in a.languages if l.id == "PowerPC:BE:64:A2ALT-32addr"][0])
failures = 0
masks = {"VX128": 0x3D0, "VX128_1": 0x7F3, "VX128_2": 0x210, "VX128_3": 0x7F0, "VX128_4": 0x730, "VX128_5": 0x10, "VX128_P": 0x630, "VX128_R": 0x390}
def xenia(w):
    for name, enc, fmt, ops, _ in ml.INSTRUCTIONS:
        m = 0xFC000000 | masks[fmt]
        if w & m == enc & m:
            return name, fmt, ops
    return None
def regs(w, fmt, ops):
    vd = (w >> 21 & 31) | (w >> 2 & 3) << 5
    va = (w >> 16 & 31) | (w >> 5 & 1) << 5 | (w >> 10 & 1) << 6
    vb = (w >> 11 & 31) | (w & 3) << 5
    out = []
    for o in dict.fromkeys(ops.split(",")):
        if o in ("D", "S"): out.append(f"vr{vd}")
        elif o == "A": out.append(f"vr{va}")
        elif o == "B": out.append(f"vr{vb}")
        elif o == "C": out.append(f"vr{w >> 6 & 7}")
        elif o == "RA0": ra = w >> 16 & 31; out.append("0" if ra == 0 else f"r{ra}")
        elif o == "RB": out.append(f"r{w >> 11 & 31}")
        elif o == "SH": out.append(hex(w >> 6 & 15))
        elif o == "IMM": out.append(hex(w >> 16 & 31))
        elif o == "SIMM": v = w >> 16 & 31; v = v - 32 if v & 16 else v; out.append(hex(v) if v >= 0 else "-" + hex(-v))
        elif o == "Z": out.append(hex(w >> 6 & 3))
        elif o == "PERM": out.append("#" + hex((w >> 6 & 7) << 5 | (w >> 16 & 31)))
    return out

pe = pefile.PE(sys.argv[1], fast_load=True)
text = [s for s in pe.sections if s.Name.startswith(b".text")][0]
data = text.get_data()
base = pe.OPTIONAL_HEADER.ImageBase + text.VirtualAddress
seen = collections.Counter(); bad = []; newly = 0; stockbad = 0; total = 0
for off in range(0, len(data) - 4, 4):
    w = struct.unpack_from(">I", data, off)[0]
    if w >> 26 not in (4, 5, 6): continue
    x = xenia(w)
    if not x: continue
    total += 1
    try:
        d = ctx.disassemble(data[off:off+4], base + off).instructions
    except Exception as e:
        d = []
    if not d:
        bad.append((hex(base+off), hex(w), x[0], "no decode")); continue
    ins = d[0]
    mn = ins.mnem.rstrip(".")
    body = ins.body.replace(" ", "")
    want = ",".join(regs(w, x[1], x[2]))
    if mn != x[0] or body.lower() != want.lower():
        bad.append((hex(base+off), hex(w), x[0], want, mn, body))
    seen[x[0]] += 1
    try:
        if not stock.disassemble(data[off:off+4], base + off).instructions: stockbad += 1
    except Exception: stockbad += 1
print(f"VMX128 words (per Xenia's table): {total}; stock A2ALT can't decode {stockbad}")
print(f"decoding: {len(bad)} mismatches"); [print(" ", b) for b in bad[:15]]
print(f"distinct instructions seen: {len(seen)} of {len(ml.INSTRUCTIONS)}; missing: {sorted(set(n for n,*_ in ml.INSTRUCTIONS) - set(seen))}")

# 1. synthetic: random operand bits for every instruction
import random
r = random.Random(1); synth_bad = []
VAR = ml.VARIABLE
for name, enc, fmt, ops, _ in ml.INSTRUCTIONS:
    for _ in range(300):
        w = enc | (r.getrandbits(21) << 11 & 0x03FFF800) | (r.getrandbits(11) & VAR[fmt])
        x = xenia(w)
        if not x or x[0] != name: continue  # (an overlap Xenia resolves the same way)
        d = ctx.disassemble(struct.pack(">I", w), 0x82000000).instructions
        got = (d[0].mnem.rstrip("."), d[0].body.replace(" ", "")) if d else None
        want = (name, ",".join(regs(w, fmt, ops)))
        if got is None or got[0] != want[0] or got[1].lower() != want[1].lower():
            synth_bad.append((name, hex(w), want, got))
print(f"synthetic: {300 * len(ml.INSTRUCTIONS)} encodings, mismatches {len(synth_bad)}"); [print(" ", b) for b in synth_bad[:10]]

# 1b. the stock constructors the language replaces (ml.XENON_REPLACED, ml.XENON_OP31): the binary's words and a
# synthetic sweep decode to the right mnemonic and registers
LANE = {0: "vaddubm", 64: "vadduhm", 1088: "vsubuhm"}
def replaced(w):
    if w >> 26 == 4 and (w & 0x7FF) in LANE: return LANE[w & 0x7FF], [f"v{w >> 21 & 31}", f"v{w >> 16 & 31}", f"v{w >> 11 & 31}"]
    if w >> 26 == 31 and not w & 1 and (w >> 1 & 0x3FF) in ml.XENON_OP31:
        ra = w >> 16 & 31
        return ml.XENON_OP31[w >> 1 & 0x3FF][0], [f"v{w >> 21 & 31}", "0" if ra == 0 else f"r{ra}", f"r{w >> 11 & 31}"]
    return None
def decode_as(w):
    try:
        d = ctx.disassemble(struct.pack(">I", w), 0x82000000).instructions
    except Exception:
        d = []
    return (d[0].mnem, d[0].body.replace(" ", "").lower().split(",")) if d else None
rep_bad = []; rep_seen = collections.Counter()
for off in range(0, len(data) - 4, 4):
    w = struct.unpack_from(">I", data, off)[0]
    want = replaced(w)
    if want:
        rep_seen[want[0]] += 1
        if decode_as(w) != want: rep_bad.append((hex(base + off), hex(w), want, decode_as(w)))
for xo, name in list(LANE.items()):
    for _ in range(200):
        w = 4 << 26 | r.getrandbits(15) << 11 | xo
        if decode_as(w) != replaced(w): rep_bad.append((name, hex(w), replaced(w), decode_as(w)))
for xo in ml.XENON_OP31:
    for _ in range(200):
        w = 31 << 26 | r.getrandbits(15) << 11 | xo << 1
        if decode_as(w) != replaced(w): rep_bad.append((hex(w), replaced(w), decode_as(w)))
print(f"replaced constructors: in the binary {dict(rep_seen)}; {len(rep_bad)} mismatches"); [print(" ", b) for b in rep_bad[:10]]
failures += len(rep_bad)

# 2. regression: every other word decodes as the stock language decodes it
changed = []; n = 0
for off in range(0, len(data) - 4, 4):
    w = struct.unpack_from(">I", data, off)[0]
    if w >> 26 in (4, 5, 6) and xenia(w) or replaced(w): continue
    n += 1
    def dis(c):
        try:
            return c.disassemble(data[off:off+4], base + off).instructions
        except Exception:
            return []
    a = dis(ctx); b = dis(stock)
    ta = (a[0].mnem, a[0].body) if a else None
    tb = (b[0].mnem, b[0].body) if b else None
    if ta != tb:
        changed.append((hex(base + off), hex(w), tb, ta))
print(f"regression: {n} other words, {len(changed)} decode differently from stock")
print(collections.Counter((c[2][0] if c[2] else None, c[3][0] if c[3] else None) for c in changed).most_common(15))

failures += len(bad) + len(synth_bad) + len(changed)

# 4. semantics
R = ctx.registers
M = (1 << 128) - 1

def vreg(n):
    return R[f"vs{32 + n}"] if n < 32 else R[f"vr{n}"]

class Machine:
    def __init__(s, rng):
        s.space = {"register": bytearray(0x40000), "unique": bytearray(0x1000000), "ram": {}}
        s.rng = rng
    def rd(s, vn):
        sp = vn.space.name
        if sp == "const": return vn.offset
        if sp == "ram":
            return int.from_bytes(bytes(s.space["ram"].get((vn.offset + i) & 0xFFFFFFFF, 0) for i in range(vn.size)), "big")
        b = s.space[sp]; return int.from_bytes(b[vn.offset:vn.offset + vn.size], "big")
    def wr(s, vn, v):
        v &= (1 << (8 * vn.size)) - 1
        sp = vn.space.name
        if sp == "ram":
            for i, x in enumerate(v.to_bytes(vn.size, "big")): s.space["ram"][(vn.offset + i) & 0xFFFFFFFF] = x
            return
        s.space[sp][vn.offset:vn.offset + vn.size] = v.to_bytes(vn.size, "big")
    def load(s, addr, n):
        return int.from_bytes(bytes(s.space["ram"].get((addr + i) & 0xFFFFFFFF, 0) for i in range(n)), "big")
    def store(s, addr, n, v):
        for i, x in enumerate(v.to_bytes(n, "big")): s.space["ram"][(addr + i) & 0xFFFFFFFF] = x
    def run(s, word):
        tx = ctx.translate(struct.pack(">I", word), 0x82000000)
        for op in tx.ops:
            o, ins, out = op.opcode, op.inputs, op.output
            if o == O.IMARK: continue
            a = [s.rd(v) for v in ins]
            bits = lambda v: 8 * v.size
            if o == O.COPY: r = a[0]
            elif o == O.LOAD: s.wr(out, s.load(a[1] & 0xFFFFFFFF, out.size)); continue
            elif o == O.STORE: s.store(a[1] & 0xFFFFFFFF, ins[2].size, a[2]); continue
            elif o == O.INT_ADD: r = a[0] + a[1]
            elif o == O.INT_SUB: r = a[0] - a[1]
            elif o == O.INT_MULT: r = a[0] * a[1]
            elif o == O.INT_AND: r = a[0] & a[1]
            elif o == O.INT_OR: r = a[0] | a[1]
            elif o == O.INT_XOR: r = a[0] ^ a[1]
            elif o == O.INT_NEGATE: r = ~a[0]
            elif o == O.INT_LEFT: r = 0 if a[1] >= bits(ins[0]) else a[0] << a[1]
            elif o == O.INT_RIGHT: r = 0 if a[1] >= bits(ins[0]) else a[0] >> a[1]
            elif o == O.INT_ZEXT: r = a[0]
            elif o == O.INT_SEXT: n = bits(ins[0]); r = a[0] - (1 << n) if a[0] >> (n - 1) & 1 else a[0]
            elif o == O.INT_EQUAL: r = int(a[0] == a[1])
            elif o == O.INT_NOTEQUAL: r = int(a[0] != a[1])
            elif o == O.SUBPIECE: r = a[0] >> (8 * a[1])
            elif o == O.PIECE: r = a[0] << bits(ins[1]) | a[1]
            elif o == O.CALLOTHER:
                if out is not None: r = s.rng.getrandbits(8 * out.size)  # an opaque vector operation
                else: continue
            else: raise SystemExit(f"unhandled {o}")
            s.wr(out, r)

def words(v): return [(v >> (96 - 32 * i)) & 0xFFFFFFFF for i in range(4)]
def from_words(w): return (w[0] << 96) | (w[1] << 64) | (w[2] << 32) | w[3]

def encode(name, d, a, b, ra=0, rb=0, imm=0, sh=0, z=0, perm=0, rc=0):
    _, enc, fmt, ops, _ = next(i for i in ml.INSTRUCTIONS if i[0] == name)
    w = enc
    w |= (d & 31) << 21 | (d >> 5 & 3) << 2
    if fmt == "VX128_1": return w | (ra & 31) << 16 | (rb & 31) << 11
    w |= (b & 31) << 11 | (b >> 5 & 3)
    if fmt in ("VX128", "VX128_2", "VX128_5", "VX128_R"): w |= (a & 31) << 16 | (a >> 5 & 1) << 5 | (a >> 6 & 1) << 10
    if fmt == "VX128_3": w |= (imm & 31) << 16
    if fmt == "VX128_4": w |= (imm & 31) << 16 | (z & 3) << 6
    if fmt == "VX128_5": w |= (sh & 15) << 6
    if fmt == "VX128_P": w |= (perm & 31) << 16 | (perm >> 5 & 7) << 6
    if fmt == "VX128_R": w |= rc << 6
    return w

rng = random.Random(7); sem_bad = 0; count = 0
def check(name, want, got, info):
    global sem_bad, count
    count += 1
    if want != got:
        sem_bad += 1
        if sem_bad < 12: print("MISMATCH", name, info, hex(want), hex(got))

for t in range(400):
    m = Machine(rng)
    d, a, b = rng.randrange(128), rng.randrange(128), rng.randrange(128)
    va, vb, vd = rng.getrandbits(128), rng.getrandbits(128), rng.getrandbits(128)
    def setup():
        m.__init__(rng)
        m.wr(vreg(a), va); m.wr(vreg(b), vb); m.wr(vreg(d), vd)
        for i in range(32): m.wr(R[f"r{i}"], 0)
    # logic, select
    for name, f in (("vand128", lambda: va & vb), ("vandc128", lambda: va & ~vb & M), ("vor128", lambda: va | vb),
                    ("vxor128", lambda: va ^ vb), ("vnor128", lambda: ~(va | vb) & M)):
        if len({a, b, d}) == 3:  # (aliased registers: the setup overwrote a source)
            setup(); m.run(encode(name, d, a, b))
            check(name, f(), m.rd(vreg(d)), (a, b, d))
    if len({a, b, d}) == 3:
        setup(); m.run(encode("vsel128", d, a, b)); check("vsel128", (va & ~vd | vb & vd) & M, m.rd(vreg(d)), ())
        sh = rng.randrange(16); setup(); m.run(encode("vsldoi128", d, a, b, sh=sh))
        check("vsldoi128", ((va << 128 | vb) << (8 * sh) >> 128) & M, m.rd(vreg(d)), sh)
        setup(); m.run(encode("vmrghw128", d, a, b)); A, B = words(va), words(vb)
        check("vmrghw128", from_words([A[0], B[0], A[1], B[1]]), m.rd(vreg(d)), ())
        setup(); m.run(encode("vmrglw128", d, a, b))
        check("vmrglw128", from_words([A[2], B[2], A[3], B[3]]), m.rd(vreg(d)), ())
    if d != b:
        imm = rng.randrange(32); setup(); m.run(encode("vspltw128", d, 0, b, imm=imm))
        check("vspltw128", from_words([words(vb)[imm & 3]] * 4), m.rd(vreg(d)), imm)
        perm = rng.randrange(256); setup(); m.run(encode("vpermwi128", d, 0, b, perm=perm)); W = words(vb)
        check("vpermwi128", from_words([W[perm >> 6 & 3], W[perm >> 4 & 3], W[perm >> 2 & 3], W[perm & 3]]), m.rd(vreg(d)), perm)
        imm, z = rng.randrange(16), rng.randrange(4); setup(); m.run(encode("vrlimi128", d, 0, b, imm=imm, z=z))
        rot = W[z:] + W[:z]; D = words(vd)
        check("vrlimi128", from_words([rot[i] if imm >> (3 - i) & 1 else D[i] for i in range(4)]), m.rd(vreg(d)), (imm, z))
    simm = rng.randrange(32); setup(); m.run(encode("vspltisw128", d, 0, 0, imm=simm))
    v = (simm - 32 if simm & 16 else simm) & 0xFFFFFFFF
    check("vspltisw128", from_words([v] * 4), m.rd(vreg(d)), simm)
    # memory: ea = (ra|0) + rb
    ra, rb = rng.randrange(1, 32), rng.randrange(1, 32)
    if ra != rb:
        base = 0x40001000 + rng.randrange(0, 0x1000, 16); off = rng.randrange(64)
        block = rng.getrandbits(128)
        def msetup():
            setup(); m.wr(R[f"r{ra}"], base); m.wr(R[f"r{rb}"], off)
            m.store((base + off) & ~15, 16, block)
        ea = base + off; n = ea & 15
        msetup(); m.run(encode("lvx128", d, 0, 0, ra=ra, rb=rb)); check("lvx128", block, m.rd(vreg(d)), ea)
        msetup(); m.run(encode("lvlx128", d, 0, 0, ra=ra, rb=rb)); check("lvlx128", (block << (8 * n)) & M, m.rd(vreg(d)), n)
        msetup(); m.run(encode("lvrx128", d, 0, 0, ra=ra, rb=rb)); check("lvrx128", 0 if n == 0 else block >> (8 * (16 - n)), m.rd(vreg(d)), n)
        msetup(); m.run(encode("stvx128", d, 0, 0, ra=ra, rb=rb)); check("stvx128", vd, m.load(ea & ~15, 16), ea)
        msetup(); m.run(encode("stvewx128", d, 0, 0, ra=ra, rb=rb)); check("stvewx128", words(vd)[(ea & 12) >> 2], m.load(ea & ~3, 4), ea)
        for name, xo, f in (("lvlx", 519, lambda: (block << (8 * n)) & M),
                            ("lvrx", 551, lambda: 0 if n == 0 else block >> (8 * (16 - n)))):
            msetup(); m.run(31 << 26 | (d & 31) << 21 | ra << 16 | rb << 11 | xo << 1)
            check(name, f(), m.rd(vreg(d & 31)), n)
    # the modulo lane adds and subtracts
    if len({a & 31, b & 31, d & 31}) == 3:
        for xo, width, f in ((0, 1, lambda x, y: x + y), (64, 2, lambda x, y: x + y), (1088, 2, lambda x, y: x - y)):
            m.__init__(rng); m.wr(vreg(a & 31), va); m.wr(vreg(b & 31), vb)
            m.run(4 << 26 | (d & 31) << 21 | (a & 31) << 16 | (b & 31) << 11 | xo)
            mask = (1 << 8 * width) - 1
            want = sum((f(va >> 8 * width * i & mask, vb >> 8 * width * i & mask) & mask) << 8 * width * i for i in range(16 // width))
            check(LANE[xo], want, m.rd(vreg(d & 31)), ())
    # compare record form: CR6 from the result
    setup(); m.run(encode("vcmpeqfp128", d, a, b, rc=1)); res = m.rd(vreg(d))
    check("vcmpeqfp128.", (8 if res == M else 0) | (2 if res == 0 else 0), m.rd(R["cr6"]), ())
print(f"semantics: {count} checks, {sem_bad} mismatches")

failures += sem_bad
shutil.rmtree(TMP, ignore_errors=True)
sys.exit(1 if failures else 0)
