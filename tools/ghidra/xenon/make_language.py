#!/usr/bin/env python3
"""Add the Xbox 360's CPU (Xenon) to a Ghidra install's PowerPC languages: Power ISA with AltiVec plus VMX128.

    python3 tools/ghidra/xenon/make_language.py <Ghidra>/Ghidra/Processors/PowerPC/data/languages

Writes these files into that folder, then <Ghidra>/support/sleigh compiles xenon_be.slaspec:
  vmx128.sinc       the VMX128 instructions, generated from INSTRUCTIONS below (Xenia's dcbz128, 0x7C2007EC, is
                    the stock language's dcbzl already)
  xenon_*.sinc      every file the stock ppc_64_isa_altivec_be.slaspec includes, without the instructions on
                    primary opcodes 4, 5 and 6 the Xenon doesn't have (later Power ISA additions, other families'
                    extensions), whose patterns would otherwise win over VMX128's
  xenon_be.slaspec  the stock ppc_64_isa_altivec_be.slaspec (as installed) including those copies and vmx128.sinc
  xenon.ldefs       the language PowerPC:BE:64:Xenon-32addr (64-bit registers, 32-bit addresses; ppc_64.pspec,
                    ppc_64_32.cspec), alongside the stock ppc.ldefs

Encodings, formats and operand roles are Xenia's (src/xenia/cpu/ppc: ppc_opcode_table_gen.cc, ppc_instr.h,
ppc_emit_altivec.cc). VMX128 has 128 vector registers whose numbers are split across the word:
  VD128 = VD128l (21..25) | VD128h (2..3) << 5          VB128 = VB128l (11..15) | VB128h (0..1) << 5
  VA128 = VA128l (16..20) | VA128h (5) << 5 | VA128H (10) << 6                   VC = 6..8 (vr0..vr7 only)
Sleigh can't attach registers to a split field, so each register operand is a subtable with one constructor per
value of the high bits, each over its own alias of the low field attached to that group of 32 registers.
vr0..vr31 are AltiVec's v0..v31 (the VSX registers vs32..vs63, as the stock language exports them); vr32..vr127 are
new registers.

Semantics: real p-code for the loads and stores (including the unaligned left/right forms), the logic operations,
select, splats, merges, octet shifts, word permutes and rotates, and the compares' CR6 update (all true: 8, none
true: 2). The rest are named operations, with the stock AltiVec name where AltiVec has the same operation (read from
the installed altivec.sinc, so they always match) and a new name where it hasn't (vmulfp, the dot products, D3D
packing).
"""
import re
import sys
from pathlib import Path

# The Xenon's AltiVec (opcode 4, AltiVec 1.0 as Power ISA 2.03 has it), from Xenia's opcode table. The stock
# files also have later Power ISA additions (vcmpequd, maddhdu, ...) whose patterns are more specific than some
# VMX128 ones and would win over them; constructors on opcodes 4, 5 and 6 not in this list are left out.
XENON_ALTIVEC = {
    "mfvscr", "mtvscr", "vaddcuw", "vaddfp", "vaddsbs", "vaddshs", "vaddsws", "vaddubm", "vaddubs", "vadduhm",
    "vadduhs", "vadduwm", "vadduws", "vand", "vandc", "vavgsb", "vavgsh", "vavgsw", "vavgub", "vavguh", "vavguw",
    "vcfsx", "vcfux", "vcmpbfp", "vcmpeqfp", "vcmpequb", "vcmpequh", "vcmpequw", "vcmpgefp", "vcmpgtfp",
    "vcmpgtsb", "vcmpgtsh", "vcmpgtsw", "vcmpgtub", "vcmpgtuh", "vcmpgtuw", "vctsxs", "vctuxs", "vexptefp",
    "vlogefp", "vmaddfp", "vmaxfp", "vmaxsb", "vmaxsh", "vmaxsw", "vmaxub", "vmaxuh", "vmaxuw", "vmhaddshs",
    "vmhraddshs", "vminfp", "vminsb", "vminsh", "vminsw", "vminub", "vminuh", "vminuw", "vmladduhm", "vmrghb",
    "vmrghh", "vmrghw", "vmrglb", "vmrglh", "vmrglw", "vmsummbm", "vmsumshm", "vmsumshs", "vmsumubm", "vmsumuhm",
    "vmsumuhs", "vmulesb", "vmulesh", "vmuleub", "vmuleuh", "vmulosb", "vmulosh", "vmuloub", "vmulouh", "vnmsubfp",
    "vnor", "vor", "vperm", "vpkpx", "vpkshss", "vpkshus", "vpkswss", "vpkswus", "vpkuhum", "vpkuhus", "vpkuwum",
    "vpkuwus", "vrefp", "vrfim", "vrfin", "vrfip", "vrfiz", "vrlb", "vrlh", "vrlw", "vrsqrtefp", "vsel", "vsl",
    "vslb", "vsldoi", "vslh", "vslo", "vslw", "vspltb", "vsplth", "vspltisb", "vspltish", "vspltisw", "vspltw",
    "vsr", "vsrab", "vsrah", "vsraw", "vsrb", "vsrh", "vsro", "vsrw", "vsubcuw", "vsubfp", "vsubsbs", "vsubshs",
    "vsubsws", "vsububm", "vsububs", "vsubuhm", "vsubuhs", "vsubuwm", "vsubuws", "vsum2sws", "vsum4sbs",
    "vsum4shs", "vsum4ubs", "vsumsws", "vupkhpx", "vupkhsb", "vupkhsh", "vupklpx", "vupklsb", "vupklsh", "vxor",
}

# name, encoding (Xenia), format, operands (assembly order), semantics key
INSTRUCTIONS = [
    ("lvsl128", 0x10000003, "VX128_1", "D,RA0,RB", "pcode:loadVectorForShiftLeft"),
    ("lvsr128", 0x10000043, "VX128_1", "D,RA0,RB", "pcode:loadVectorForShiftRight"),
    ("lvewx128", 0x10000083, "VX128_1", "D,RA0,RB", "pcode:loadVectorElementWordIndexed"),
    ("lvx128", 0x100000C3, "VX128_1", "D,RA0,RB", "lvx"),
    ("stvewx128", 0x10000183, "VX128_1", "S,RA0,RB", "stvewx"),
    ("stvx128", 0x100001C3, "VX128_1", "S,RA0,RB", "stvx"),
    ("lvxl128", 0x100002C3, "VX128_1", "D,RA0,RB", "lvx"),
    ("stvxl128", 0x100003C3, "VX128_1", "S,RA0,RB", "stvx"),
    ("lvlx128", 0x10000403, "VX128_1", "D,RA0,RB", "lvlx"),
    ("lvrx128", 0x10000443, "VX128_1", "D,RA0,RB", "lvrx"),
    ("stvlx128", 0x10000503, "VX128_1", "S,RA0,RB", "store:storeVectorLeftIndexed"),
    ("stvrx128", 0x10000543, "VX128_1", "S,RA0,RB", "store:storeVectorRightIndexed"),
    ("lvlxl128", 0x10000603, "VX128_1", "D,RA0,RB", "lvlx"),
    ("lvrxl128", 0x10000643, "VX128_1", "D,RA0,RB", "lvrx"),
    ("stvlxl128", 0x10000703, "VX128_1", "S,RA0,RB", "store:storeVectorLeftIndexed"),
    ("stvrxl128", 0x10000743, "VX128_1", "S,RA0,RB", "store:storeVectorRightIndexed"),
    ("vsldoi128", 0x10000010, "VX128_5", "D,A,B,SH", "vsldoi"),
    ("vperm128", 0x14000000, "VX128_2", "D,A,B,C", "op:vperm:A,B,C"),
    ("vaddfp128", 0x14000010, "VX128", "D,A,B", "op:vaddfp:A,B"),
    ("vsubfp128", 0x14000050, "VX128", "D,A,B", "op:vsubfp:A,B"),
    ("vmulfp128", 0x14000090, "VX128", "D,A,B", "new:vectorMultiplyFloatingPoint:A,B"),
    ("vmaddfp128", 0x140000D0, "VX128", "D,A,B,D", "op:vmaddfp:A,B,D"),
    ("vmaddcfp128", 0x14000110, "VX128", "D,A,D,B", "op:vmaddfp:A,D,B"),
    ("vnmsubfp128", 0x14000150, "VX128", "D,A,B,D", "op:vnmsubfp:A,B,D"),
    ("vmsum3fp128", 0x14000190, "VX128", "D,A,B", "new:vectorDotProduct3FloatingPoint:A,B"),
    ("vmsum4fp128", 0x140001D0, "VX128", "D,A,B", "new:vectorDotProduct4FloatingPoint:A,B"),
    ("vpkshss128", 0x14000200, "VX128", "D,A,B", "op:vpkshss:A,B"),
    ("vand128", 0x14000210, "VX128", "D,A,B", "logic:A & B"),
    ("vpkshus128", 0x14000240, "VX128", "D,A,B", "op:vpkshus:A,B"),
    ("vandc128", 0x14000250, "VX128", "D,A,B", "logic:A & ~B"),
    ("vpkswss128", 0x14000280, "VX128", "D,A,B", "op:vpkswss:A,B"),
    ("vnor128", 0x14000290, "VX128", "D,A,B", "logic:~(A | B)"),
    ("vpkswus128", 0x140002C0, "VX128", "D,A,B", "op:vpkswus:A,B"),
    ("vor128", 0x140002D0, "VX128", "D,A,B", "logic:A | B"),
    ("vpkuhum128", 0x14000300, "VX128", "D,A,B", "op:vpkuhum:A,B"),
    ("vxor128", 0x14000310, "VX128", "D,A,B", "logic:A ^ B"),
    ("vpkuhus128", 0x14000340, "VX128", "D,A,B", "op:vpkuhus:A,B"),
    ("vsel128", 0x14000350, "VX128", "D,A,B,D", "vsel"),
    ("vpkuwum128", 0x14000380, "VX128", "D,A,B", "op:vpkuwum:A,B"),
    ("vslo128", 0x14000390, "VX128", "D,A,B", "op:vslo:A,B"),
    ("vpkuwus128", 0x140003C0, "VX128", "D,A,B", "op:vpkuwus:A,B"),
    ("vsro128", 0x140003D0, "VX128", "D,A,B", "op:vsro:A,B"),
    ("vcmpeqfp128", 0x18000000, "VX128_R", "D,A,B", "cmp:vcmpeqfp"),
    ("vrlw128", 0x18000050, "VX128", "D,A,B", "op:vrlw:A,B"),
    ("vcmpgefp128", 0x18000080, "VX128_R", "D,A,B", "cmp:vcmpgefp"),
    ("vslw128", 0x180000D0, "VX128", "D,A,B", "op:vslw:A,B"),
    ("vcmpgtfp128", 0x18000100, "VX128_R", "D,A,B", "cmp:vcmpgtfp"),
    ("vsraw128", 0x18000150, "VX128", "D,A,B", "op:vsraw:A,B"),
    ("vcmpbfp128", 0x18000180, "VX128_R", "D,A,B", "cmp:vcmpbfp"),
    ("vsrw128", 0x180001D0, "VX128", "D,A,B", "op:vsrw:A,B"),
    ("vcmpequw128", 0x18000200, "VX128_R", "D,A,B", "cmp:vcmpequw"),
    ("vpermwi128", 0x18000210, "VX128_P", "D,B,PERM", "vpermwi"),
    ("vcfpsxws128", 0x18000230, "VX128_3", "D,B,IMM", "op:vctsxs:B,IMM"),
    ("vcfpuxws128", 0x18000270, "VX128_3", "D,B,IMM", "op:vctuxs:B,IMM"),
    ("vmaxfp128", 0x18000280, "VX128", "D,A,B", "op:vmaxfp:A,B"),
    ("vcsxwfp128", 0x180002B0, "VX128_3", "D,B,IMM", "op:vcfsx:B,IMM"),
    ("vminfp128", 0x180002C0, "VX128", "D,A,B", "op:vminfp:A,B"),
    ("vcuxwfp128", 0x180002F0, "VX128_3", "D,B,IMM", "op:vcfux:B,IMM"),
    ("vmrghw128", 0x18000300, "VX128", "D,A,B", "merge:high"),
    ("vrfim128", 0x18000330, "VX128_3", "D,B", "op:vrfim:B"),
    ("vmrglw128", 0x18000340, "VX128", "D,A,B", "merge:low"),
    ("vrfin128", 0x18000370, "VX128_3", "D,B", "op:vrfin:B"),
    ("vupkhsb128", 0x18000380, "VX128", "D,B", "op:vupkhsb:B"),
    ("vrfip128", 0x180003B0, "VX128_3", "D,B", "op:vrfip:B"),
    ("vupklsb128", 0x180003C0, "VX128", "D,B", "op:vupklsb:B"),
    ("vrfiz128", 0x180003F0, "VX128_3", "D,B", "op:vrfiz:B"),
    ("vpkd3d128", 0x18000610, "VX128_4", "D,B,IMM,Z", "new:vectorPackD3D:D,B,IMM,Z"),
    ("vrefp128", 0x18000630, "VX128_3", "D,B", "op:vrefp:B"),
    ("vrsqrtefp128", 0x18000670, "VX128_3", "D,B", "op:vrsqrtefp:B"),
    ("vexptefp128", 0x180006B0, "VX128_3", "D,B", "op:vexptefp:B"),
    ("vlogefp128", 0x180006F0, "VX128_3", "D,B", "op:vlogefp:B"),
    ("vrlimi128", 0x18000710, "VX128_4", "D,B,IMM,Z", "vrlimi"),
    ("vspltw128", 0x18000730, "VX128_3", "D,B,IMM", "vspltw"),
    ("vspltisw128", 0x18000770, "VX128_3", "D,SIMM", "vspltisw"),
    ("vupkd3d128", 0x180007F0, "VX128_3", "D,B,IMM", "new:vectorUnpackD3D:B,IMM"),
]

# Bits of the low 11 that each format leaves to operands (everything else is fixed by the encoding): Xenia's masks
# 0x3D0, 0x7F3, 0x210, 0x7F0, 0x730, 0x10, 0x630, 0x390
VARIABLE = {
    "VX128": 0x003 | 0x00C | 0x020 | 0x400,
    "VX128_1": 0x00C,
    "VX128_2": 0x003 | 0x00C | 0x020 | 0x1C0 | 0x400,
    "VX128_3": 0x003 | 0x00C,
    "VX128_4": 0x003 | 0x00C | 0x0C0,
    "VX128_5": 0x003 | 0x00C | 0x020 | 0x3C0 | 0x400,
    "VX128_P": 0x003 | 0x00C | 0x1C0,
    "VX128_R": 0x003 | 0x00C | 0x020 | 0x040 | 0x400,
}
XENIA_MASK = {"VX128": 0x3D0, "VX128_1": 0x7F3, "VX128_2": 0x210, "VX128_3": 0x7F0, "VX128_4": 0x730,
              "VX128_5": 0x10, "VX128_P": 0x630, "VX128_R": 0x390}


def fixed_constraints(enc, fmt):
    """The constraints on the low 11 bits: one per bit the format fixes (x_b0 .. x_b10), and the primary opcode."""
    fixed = 0x7FF & ~VARIABLE[fmt]
    assert fixed == XENIA_MASK[fmt], (fmt, hex(fixed))
    parts = [f"x_op={enc >> 26}"]
    for bit in range(11):
        if fixed >> bit & 1:
            parts.append(f"x_b{bit}={enc >> bit & 1}")
    return " & ".join(parts)


# Stock constructors replaced below (XENON_EXTRA): the modulo adds and subtracts are written per lane with dozens
# of operand subtables, which overflows the sleigh parser ("out of state space") on every encoding, in the stock
# language too; and the Xenon's unaligned loads and stores (lvlx ... stvrxl) sit on opcode-31 encodings that the
# stock language gives to the e500's stvepx and stvepxl.
XENON_REPLACED = {"vaddubm", "vadduhm", "vsubuhm"}
XENON_OP31 = {519: ("lvlx", "lvlx"), 775: ("lvlxl", "lvlx"), 551: ("lvrx", "lvrx"), 807: ("lvrxl", "lvrx"),
              647: ("stvlx", "store:storeVectorLeftIndexed"), 903: ("stvlxl", "store:storeVectorLeftIndexed"),
              679: ("stvrx", "store:storeVectorRightIndexed"), 935: ("stvrxl", "store:storeVectorRightIndexed")}


def lanes(op, width):
    """vrD = vrA op vrB, lane by lane (modulo), for width-byte lanes: each lane by truncation, so no constant is
    wider than 8 bytes."""
    out = []
    for i in range(16 // width):
        k = width * i
        out.append(f"local lane_a{i}:{width} = vrA({k}); local lane_b{i}:{width} = vrB({k}); local lane_r{i}:16 = zext(lane_a{i} {op} lane_b{i});")
    out.append("vrD = " + " | ".join(f"(lane_r{i} << {8 * width * i})" for i in range(16 // width)) + ";")
    return "\n\t".join(out)


def xenon_extra(new_ops):
    """Constructors for the stock ones XENON_REPLACED and XENON_OP31 take the place of."""
    out = []
    for name, xo, op, width in (("vaddubm", 0, "+", 1), ("vadduhm", 64, "+", 2), ("vsubuhm", 1088, "-", 2)):
        out.append(f":{name} vrD,vrA,vrB is OP=4 & vrD & vrA & vrB & XOP_0_10={xo}")
        out.append("{\n\t" + lanes(op, width) + "\n}\n")
    ea = "local ea:$(REGISTER_SIZE) = RA_OR_ZERO + B;"
    for xo, (name, kind) in sorted(XENON_OP31.items()):
        if kind.startswith("store:"):
            new_ops.add(kind.split(":")[1])
            out.append(f":{name} vrS,RA_OR_ZERO,B is OP=31 & vrS & RA_OR_ZERO & B & XOP_1_10={xo} & Rc=0")
            out.append("{\n\t" + ea + f"\n\t{kind.split(':')[1]}(vrS, ea);\n}}\n")
            continue
        shift = "block << (n * 8)" if kind == "lvlx" else "block >> ((16 - n) * 8)"
        out.append(f":{name} vrD,RA_OR_ZERO,B is OP=31 & vrD & RA_OR_ZERO & B & XOP_1_10={xo} & Rc=0")
        out.append("{\n\t" + "\n\t".join([ea, "local block:16 = *[ram]:16 (ea & ~0xf);",
                                              "local n:16 = zext(ea & 0xf);", f"vrD = {shift};"]) + "\n}\n")
    return out


def xenon_filter(text: str, name: str) -> str:
    """A stock .sinc without the constructors the Xenon doesn't have: on the Xenon, primary opcodes 4, 5 and 6 are
    AltiVec (XENON_ALTIVEC) and VMX128 only, so any other constructor on them is left out."""
    out, lines, i, dropped = [], text.splitlines(), 0, []
    while i < len(lines):
        line = lines[i]
        m = re.match(r"^:(\w+)", line)
        if not m:
            out.append(line)
            i += 1
            continue
        # the constructor runs from its ":" line to the "}" that closes its first "{"
        j, depth, opened = i, 0, False
        while True:
            code = lines[j].split("#", 1)[0]
            depth += code.count("{") - code.count("}")
            opened = opened or "{" in code
            if opened and depth == 0:
                break
            j += 1
        chunk = lines[i:j + 1]
        pattern = re.search(r"\bis\b(.*)", " ".join(chunk[:2]))
        op = pattern and re.search(r"\bOP=([456])\b", pattern.group(1))
        xo31 = pattern and re.search(r"\bOP=31\b.*\bXOP_1_10=(\d+)", pattern.group(1))
        if (op and (op.group(1) != "4" or m.group(1) not in XENON_ALTIVEC or m.group(1) in XENON_REPLACED)) or \
                (xo31 and int(xo31.group(1)) in XENON_OP31):
            dropped.append(m.group(1))
        else:
            out += chunk
        i = j + 1
    if dropped:
        print(f"  {name}: left out {len(dropped)}: {' '.join(sorted(set(dropped)))}")
    return "\n".join(out) + "\n"


def stock_ops(altivec: str) -> dict:
    """Each AltiVec mnemonic's named operation in the installed altivec.sinc (vrD = NAME(...))."""
    ops = {}
    for m in re.finditer(r"^:(\w+)\.?\s[^\n]*\n\{(.*?)\n\}", altivec, re.M | re.S):
        call = re.search(r"=\s*(\w+)\s*\(", m.group(2))
        if call and m.group(1) not in ops:
            ops[m.group(1)] = call.group(1)
    return ops


def registers():
    out = []
    out.append("# vr32..vr127: VMX128's vector registers beyond AltiVec's 32 (vr0..vr31 are AltiVec's: vs32..vs63)")
    out.append("define register offset=0x20000 size=16 [")
    for row in range(32, 128, 16):
        out.append("\t" + " ".join(f"vr{n}" for n in range(row, row + 16)))
    out.append("];")
    return out


def fields():
    f = ["x_op=(26,31)"]
    f += [f"x_b{b}=({b},{b})" for b in range(11)]
    f += ["x_vdl=(21,25)", "x_val=(16,20)", "x_vbl=(11,15)", "x_vdh=(2,3)", "x_vbh=(0,1)", "x_vah=(5,5)",
          "x_vaH=(10,10)", "x_vc=(6,8)", "x_sh=(6,9)", "x_imm=(16,20)", "x_simm=(16,20) signed", "x_z=(6,7)",
          "x_permh=(6,8)", "x_perml=(16,20)", "x_rc=(6,6)", "x_ra=(16,20)", "x_rb=(11,15)", "x_rt=(21,25)",
          "x_ra0=(16,20)"]
    # one alias of each low register field per group of 32
    for g in range(4):
        f += [f"x_vd{g}=(21,25)", f"x_va{g}=(16,20)", f"x_vb{g}=(11,15)"]
    f += ["x_vcR=(6,8)"]
    return f


def group_names(g):
    return [f"vr{n}" for n in range(32 * g, 32 * g + 32)]


def attaches():
    out = []
    vsx = [f"vs{n}" for n in range(32, 64)]
    out.append(f"attach variables [ x_vd0 x_va0 x_vb0 ] [ {' '.join(vsx)} ];")
    for g in range(1, 4):
        out.append(f"attach variables [ x_vd{g} x_va{g} x_vb{g} ] [ {' '.join(group_names(g))} ];")
    out.append(f"attach variables [ x_vcR ] [ {' '.join(vsx[:8])} ];")
    # group 0 is displayed with AltiVec's numbering (vr0..vr31) while exporting the VSX register, as stock does
    out.append(f"attach names [ x_vdl x_val x_vbl ] [ {' '.join(group_names(0))} ];")
    out.append(f"attach names [ x_vc ] [ {' '.join(group_names(0)[:8])} ];")
    gprs = " ".join(f"r{n}" for n in range(32))
    out.append(f"attach variables [ x_ra x_rb ] [ {gprs} ];")
    return out


def operand_tables():
    out = []
    # VD128: high bits 2..3; group 0 shows AltiVec's names (vr0..vr31) but exports the VSX register, as stock does
    for g in range(4):
        disp = "x_vdl" if g == 0 else f"x_vd{g}"
        cons = f"x_vdl & x_vd0 & x_vdh=0" if g == 0 else f"x_vd{g} & x_vdh={g}"
        out.append(f"vD128: {disp} is {cons} {{ export x_vd{g}; }}")
    for g in range(4):
        h, H = g & 1, g >> 1
        disp = "x_val" if g == 0 else f"x_va{g}"
        cons = (f"x_val & x_va0" if g == 0 else f"x_va{g}") + f" & x_vah={h} & x_vaH={H}"
        out.append(f"vA128: {disp} is {cons} {{ export x_va{g}; }}")
    for g in range(4):
        disp = "x_vbl" if g == 0 else f"x_vb{g}"
        cons = (f"x_vbl & x_vb0" if g == 0 else f"x_vb{g}") + f" & x_vbh={g}"
        out.append(f"vB128: {disp} is {cons} {{ export x_vb{g}; }}")
    out.append("vC128: x_vc is x_vc & x_vcR { export x_vcR; }")
    out.append("RA0_128: x_ra is x_ra { export x_ra; }")
    out.append("RA0_128: 0 is x_ra0=0 { export 0:$(REGISTER_SIZE); }")
    out.append("RB_128: x_rb is x_rb { export x_rb; }")
    return out


DISPLAY = {"D": "vD128", "S": "vD128", "A": "vA128", "B": "vB128", "C": "vC128", "RA0": "RA0_128", "RB": "RB_128",
           "SH": "x_sh", "IMM": "x_imm", "SIMM": "x_simm", "Z": "x_z", "PERM": "PERM"}


def semantics(name, kind, ops, new_ops):
    v = {"D": "vD128", "A": "vA128", "B": "vB128", "C": "vC128", "IMM": "x_imm:1", "Z": "x_z:1", "S": "vD128"}
    ea = "local ea:$(REGISTER_SIZE) = RA0_128 + RB_128;"
    if kind == "lvx":
        return [ea, "vD128 = *[ram]:16 (ea & ~0xf);"]
    if kind == "stvx":
        return [ea, "*[ram]:16 (ea & ~0xf) = vD128;"]
    if kind == "stvewx":
        return [ea, "*[ram]:4 (ea & ~0x3) = vD128[(96 - ((ea & 0xc) * 8)):4];"] if False else \
            [ea, "local shift:4 = (12 - zext(ea:1 & 0xc)) * 8;", "local word:16 = vD128 >> zext(shift);",
             "*[ram]:4 (ea & ~0x3) = word:4;"]
    if kind == "lvlx":  # bytes from ea to the end of its 16-byte block, left-justified; the rest zero
        return [ea, "local block:16 = *[ram]:16 (ea & ~0xf);", "local n:16 = zext(ea & 0xf);",
                "vD128 = block << (n * 8);"]
    if kind == "lvrx":  # bytes of the 16-byte block before ea, right-justified; zero when ea is aligned
        return [ea, "local block:16 = *[ram]:16 (ea & ~0xf);", "local n:16 = zext(ea & 0xf);",
                "vD128 = block >> ((16 - n) * 8);"]
    if kind.startswith("store:"):
        op = kind.split(":")[1]
        new_ops.add(op)
        return [ea, f"{op}(vD128, ea);"]
    if kind.startswith("pcode:"):
        op = kind.split(":")[1]
        return [f"vD128 = {op}(RA0_128, RB_128);"]
    if kind.startswith("logic:"):
        expr = kind.split(":", 1)[1].replace("A", "vA128").replace("B", "vB128")
        return [f"vD128 = {expr};"]
    if kind == "vsel":  # each bit from B where D has it set, else from A
        return ["vD128 = (vA128 & ~vD128) | (vB128 & vD128);"]
    if kind == "vsldoi":
        return ["local tmp:32 = (zext(vA128) << 128) | zext(vB128);", "tmp = tmp << (x_sh:1 * 8);",
                "vD128 = tmp[128,128];"]
    if kind == "vspltw":
        return ["local b:16 = zext((3 - (x_imm:1 & 3)) * 32);", "local w:16 = (vB128 >> b) & 0xffffffff;",
                "vD128 = w | (w << 32) | (w << 64) | (w << 96);"]
    if kind == "vspltisw":
        return ["local w4:4 = sext(x_simm:1);", "local w:16 = zext(w4);",
                "vD128 = w | (w << 32) | (w << 64) | (w << 96);"]
    if kind.startswith("merge:"):  # words (0 is the most significant): high: A0 B0 A1 B1; low: A2 B2 A3 B3
        hi = kind.endswith("high")
        a0, a1 = ("96", "64") if hi else ("32", "0")
        return [f"local a0:16 = (vA128 >> {a0}) & 0xffffffff;", f"local b0:16 = (vB128 >> {a0}) & 0xffffffff;",
                f"local a1:16 = (vA128 >> {a1}) & 0xffffffff;", f"local b1:16 = (vB128 >> {a1}) & 0xffffffff;",
                "vD128 = (a0 << 96) | (b0 << 64) | (a1 << 32) | b1;"]
    if kind == "vpermwi":  # word i of D = word ((PERM >> (6 - 2i)) & 3) of B
        lines = []
        for i in range(4):
            lines.append(f"local s{i}:16 = zext((3 - ((PERM >> {6 - 2 * i}) & 3)) * 32);")  # PERM: 1 byte
            lines.append(f"local w{i}:16 = (vB128 >> s{i}) & 0xffffffff;")
        lines.append("vD128 = (w0 << 96) | (w1 << 64) | (w2 << 32) | w3;")
        return lines
    if kind == "vrlimi":  # B rotated left by Z words, then word i taken where IMM bit (3 - i) is set
        lines = ["local rot:16 = zext(x_z:1) * 32;",
                 "local wrap:16 = zext(rot != 0);",
                 "local r:16 = (vB128 << rot) | ((vB128 >> ((128 - rot) & 127)) * wrap);",
                 "local m:16 = 0;"]
        for i in range(4):
            lines.append(f"local k{i}:16 = zext((x_imm:1 >> {3 - i}) & 1);")
            lines.append(f"local word{i}:16 = zext(0xffffffff:4) << {96 - 32 * i};")
            lines.append(f"m = m | (k{i} * word{i});")
        lines.append("vD128 = (vD128 & ~m) | (r & m);")
        return lines
    if kind.startswith("cmp:"):
        stock = kind.split(":")[1]
        op = ops[stock]
        # (Ghidra's sleigh compiler takes constants of at most 8 bytes: the 16-byte ones are extended)
        return [f"vD128 = {op}(vA128, vB128);", "local none:16 = zext(0:1);", "local all:16 = ~none;",
                "cr6 = (zext(vD128 == all) << 3) | (zext(vD128 == none) << 1);"]
    if kind.startswith("op:") or kind.startswith("new:"):
        _, op, args = kind.split(":")
        if kind.startswith("op:"):
            if op not in ops:
                raise SystemExit(f"{name}: no AltiVec operation for {op} in altivec.sinc")
            op = ops[op]
        else:
            new_ops.add(op)
        call = ", ".join(v[a] for a in args.split(","))
        return [f"vD128 = {op}({call});"]
    raise SystemExit(f"{name}: unknown semantics {kind}")


def generate(altivec: str) -> str:
    ops = stock_ops(altivec)
    new_ops = set()
    body = []
    for name, enc, fmt, operands, kind in INSTRUCTIONS:
        cons = [fixed_constraints(enc, fmt)]
        names = operands.split(",")
        disp = []
        for o in dict.fromkeys(names):  # D written and read (vmaddfp128 ...) is shown once
            disp.append(DISPLAY[o])
            if DISPLAY[o].startswith(("v", "R")) and DISPLAY[o] not in cons:
                cons.append(DISPLAY[o])
            elif o in ("SH", "IMM", "SIMM", "Z"):
                cons.append(DISPLAY[o])
        if "PERM" in names:
            cons.append("PERM")
        if fmt == "VX128" and "A" not in names:
            pass  # vupk*: the A fields carry a sub-operation (Xenia: 0x60 for halfwords); left free
        cons = list(dict.fromkeys(cons))
        sem = semantics(name, kind, ops, new_ops)
        mnemonic_disp = " " + ",".join(disp) if disp else ""
        if fmt == "VX128_R":
            for rc in (0, 1):
                dot = "." if rc else ""
                lines = sem if rc else [s for s in sem if not s.startswith(("cr6 =", "local none", "local all"))]
                body.append(f":{name}{dot}{mnemonic_disp} is {' & '.join(cons)} & x_rc={rc}")
                body.append("{\n\t" + "\n\t".join(lines) + "\n}\n")
            continue
        body.append(f":{name}{mnemonic_disp} is {' & '.join(cons)}")
        body.append("{\n\t" + "\n\t".join(sem) + "\n}\n")
    body += xenon_extra(new_ops)
    out = ["# VMX128 (Xbox 360 Xenon): generated by tools/ghidra/xenon/make_language.py. Do not edit.", ""]
    out += registers()
    out += ["", "define token instr128(32)"] + ["\t" + f for f in fields()] + [";", ""]
    out += attaches() + [""]
    out += [f"define pcodeop {op};" for op in sorted(new_ops)] + [""]
    out += operand_tables()
    out += ['PERM: "#"^perm is x_permh & x_perml [ perm = (x_permh << 5) | x_perml; ] { export *[const]:1 perm; }']
    out += [""] + body
    return "\n".join(out) + "\n"


LDEFS = """<?xml version="1.0" encoding="UTF-8"?>
<!-- generated by tools/ghidra/xenon/make_language.py -->
<language_definitions>
  <language processor="PowerPC"
            endian="big"
            size="64"
            variant="Xenon-32addr"
            version="1.0"
            slafile="xenon_be.sla"
            processorspec="ppc_64.pspec"
            manualindexfile="../manuals/PowerISA.idx"
            id="PowerPC:BE:64:Xenon-32addr">
    <description>Xbox 360 Xenon: Power ISA with AltiVec and VMX128, 32-bit addressing</description>
    <truncate_space space="ram" size="4"/>
    <compiler name="default" spec="ppc_64_32.cspec" id="default"/>
    <external_name tool="IDA-PRO" name="ppc"/>
    <external_name tool="DWARF.register.mapping.file" name="ppc.dwarf"/>
  </language>
</language_definitions>
"""


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    langs = Path(sys.argv[1])
    altivec = (langs / "altivec.sinc").read_text()
    stock = (langs / "ppc_64_isa_altivec_be.slaspec").read_text()
    (langs / "vmx128.sinc").write_text(generate(altivec))
    # every file the stock language includes, filtered, as xenon_<name>; includes rewritten to the copies
    written = []

    def copy(name):
        target = f"xenon_{name}"
        if target in written:
            return target
        written.append(target)
        text = (langs / name).read_text()
        if name.endswith(".sinc"):
            text = xenon_filter(text, name)
        for inc in re.findall(r'^@include "([^"]+)"', text, re.M):
            text = text.replace(f'@include "{inc}"', f'@include "{copy(inc)}"')
        (langs / target).write_text(f"# generated by tools/ghidra/xenon/make_language.py from the stock {name}\n" + text)
        return target

    for inc in re.findall(r'^@include "([^"]+)"', stock, re.M):
        stock = stock.replace(f'@include "{inc}"', f'@include "{copy(inc)}"')
    (langs / "xenon_be.slaspec").write_text(
        "# generated by tools/ghidra/xenon/make_language.py: the stock ppc_64_isa_altivec_be.slaspec with its\n"
        "# includes filtered to the Xenon's instructions (xenon_*.sinc) and VMX128 (vmx128.sinc)\n"
        + stock.rstrip() + '\n\n@include "vmx128.sinc"\n')
    (langs / "xenon.ldefs").write_text(LDEFS)
    print(f"{langs}: vmx128.sinc ({len(INSTRUCTIONS)} instructions), xenon_be.slaspec ({len(written)} filtered "
          "includes), xenon.ldefs")


if __name__ == "__main__":
    main()
