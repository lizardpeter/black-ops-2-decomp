"""The enhanced Store DLL as it runs inside the game (tools/build_recon.py --build t6mp_msstore --enhanced).

In the game, only the enhanced build's replacements run from the DLL: the loader (runtime/loader) points each
replaced exe function at its replacement. Everything else stays the exe's own code. So inside the DLL:
- exe first: a function src/ defines that the build identifies in the exe (records/names.tsv, anchored matches) is a
  thunk into the exe's copy, ahead of src/'s definition. What the DLL still runs of its own is the replacements and
  what the Store inlined (verified through the Store functions that inline it);
- the redirect table (`t6_redirects`, exported) lists each replacement: the exe function's RVA, the replacement, and
  the first 16 bytes the exe function must start with, which the loader checks before patching anything;
- checks, before anything is written: each replaced exe function is long enough for the 14-byte jump and nothing
  else jumps into those bytes; and no trap (a function or exe data this build doesn't identify yet) is reachable
  from a replacement, which in the game would crash instead of failing a test.
"""
import hashlib
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PATCH_SIZE = 14  # jmp qword ptr [rip+0]; dq target
PROLOGUE = 16    # bytes the loader checks


# Replaced functions whose callers in the exe keep values in volatile registers across the call, as the exe's link-time
# code generation lets them (tools/recon/call_registers.py). None takes an argument on the stack, so the replacement
# can be called from a small function that saves the registers.
_KEEPS_REGISTERS = {"R_CullBoxLeaf", "Store_QuatToSkinMatrix", "Store_QuatToInverseSkinMatrix", "DB_GetZonePriority",
                    "R_AddGlassDrawSurf"}


# Win64 stack argument slots after the four register arguments. Match the entire signature so a
# changed prototype needs another review. Each trailing reference or float occupies one 8-byte slot.
_SIMD_STACK_SLOTS = {
    "?BoxInPlanes@@YAHPEBTvec4_t@@IAEBTvec3_t@@1@Z": 0,
    "?CullBoxFromCone@@YA_NAEBTvec3_t@@0M00@Z": 1,
    "?CullBoxFromConicSectionOfSphere@@YA_NAEBTvec3_t@@0MM00@Z": 2,
    "?CullSphereFromCone@@YA_NAEBTvec3_t@@0M0M@Z": 1,
    "?DObjGetBoneIndex@@YAHPEBUDObj@@IPEAEH@Z": 0,
    "?DirToByte@@YAEPEBTvec3_t@@@Z": 0,
    "?SphereInPlanes@@YAHPEBTvec4_t@@IAEBTvec3_t@@M@Z": 0,
}


def kept_registers(pe, redirects):
    """{va: registers} for the replaced functions whose callers rely on volatile registers the original leaves alone."""
    sys.path.insert(0, str(ROOT / "tools" / "recon"))
    import call_registers
    import symbols
    image = call_registers.Image(pe)
    found, unknown = {}, []
    for va, sym in redirects:
        kept = call_registers.kept(image, va)
        if not kept:
            continue
        if (sym in _SIMD_STACK_SLOTS or
                (symbols.scoped_name(sym) in _KEEPS_REGISTERS and not any(r.startswith("xmm") for r in kept))):
            found[va] = sorted(kept)
        else:
            unknown.append(f"{sym} {va:X}: " + "; ".join(f"{r} at {', '.join(f'{x:X}' for x in sites[:4])}"
                                                         for r, sites in sorted(kept.items())))
    if unknown:
        sys.exit("callers in the exe keep values in volatile registers across these replaced functions; look at the "
                 "call sites, then add the function to _KEEPS_REGISTERS:\n  " + "\n  ".join(unknown))
    return found


# Arguments narrower than 32 bits. The x64 convention leaves the register's upper bits undefined, and clang leaves them
# as they are; the exe's functions, whose callers the linker could see all of, read some of them as 32 bits (a script
# thread's number in Scr_FreeThread). C names don't show their arguments' types: {name: {argument: type}}.
_NARROW = {"unsigned char": "movzbl", "wchar_t": "movzwl", "unsigned short": "movzwl", "char": "movsbl",
           "signed char": "movsbl", "short": "movswl"}
_C_NARROW = {"BdInitializeTaskBuffer": {1: "unsigned char", 2: "unsigned char"},
             "BdHttpErrorName": {0: "unsigned char"}, "BdLobbyServiceConnect": {5: "unsigned char"}}
_ARGUMENTS = {8: ("%cl", "%dl", "%r8b", "%r9b"), 16: ("%cx", "%dx", "%r8w", "%r9w"), 32: ("%ecx", "%edx", "%r8d", "%r9d")}


def narrow_arguments(symbols_):
    """{symbol: {argument index: type}} for the functions with arguments narrower than 32 bits (bool aside: clang
    extends those)."""
    decorated = [s for s in symbols_ if s.startswith("?")]
    found = {s: _C_NARROW[s] for s in symbols_ if s in _C_NARROW}
    if not decorated:
        return found
    # a response file: the list is longer than a Windows command line
    text = subprocess.run(["llvm-undname"], input="\n".join(decorated) + "\n", capture_output=True, text=True,
                          check=True).stdout
    blocks = [b.strip().splitlines() for b in text.split("\n\n") if b.strip()]
    signatures = {b[0]: b[1] for b in blocks if len(b) > 1}
    missing = [s for s in decorated if s not in signatures]
    if missing:
        sys.exit("llvm-undname can't read: " + ", ".join(missing[:5]))
    for sym in decorated:
        signature = signatures[sym]
        end = signature.rfind(")")
        depth, start = 0, end
        while True:  # the parenthesis the parameter list opens with
            depth += {")": 1, "(": -1}.get(signature[start], 0)
            if depth == 0:
                break
            start -= 1
        types, depth = [""], 0
        for c in signature[start + 1:end]:
            depth += {"(": 1, "<": 1, ")": -1, ">": -1}.get(c, 0)
            if c == "," and depth == 0:
                types.append("")
            else:
                types[-1] += c
        member = re.match(r"(?:public|protected|private): (?!static )", signature) is not None
        narrow = {i + member: t.strip() for i, t in enumerate(types) if t.strip() in _NARROW}
        if narrow:
            found[sym] = narrow
    return found


def widen_asm(narrow):
    """The narrow arguments extended to 32 bits, before the jump into the exe. An argument on the stack is in the
    callee's to change; rax is free there."""
    out = []
    for i, kind in sorted(narrow.items()):
        op = _NARROW[kind]
        if i < 4:
            out.append(f"\t{op} {_ARGUMENTS[8 if op[4] == 'b' else 16][i]}, {_ARGUMENTS[32][i]}")
        else:
            out += [f"\t{op} {8 + 8 * i}(%rsp), %eax", f"\tmovl %eax, {8 + 8 * i}(%rsp)"]
    return out


def _save_call(sym, regs):
    """Win64 call with independent shadow space and a save area above the outgoing arguments."""
    slots = _SIMD_STACK_SLOTS.get(sym, 0)
    offset = 32 + 8 * slots
    saved = []
    for reg in regs:
        vector = reg.startswith("xmm")
        saved.append(("movups" if vector else "movq", reg, offset))
        offset += 16 if vector else 8
    size = offset + (8 - offset) % 16  # RSP mod 16 is 8 on entry, 0 before call
    asm = [f"\tsubq ${size}, %rsp", f"\t.seh_stackalloc {size}", "\t.seh_endprologue"]
    # The original return address precedes the caller's shadow space. RAX is scratch until the result.
    for at in range(32, 32 + slots * 8, 8):
        asm += [f"\tmovq {size + 8 + at}(%rsp), %rax", f"\tmovq %rax, {at}(%rsp)"]
    asm += [f"\t{op} %{reg}, {at}(%rsp)" for op, reg, at in saved]
    asm += [f'\tcallq "{sym}"']
    asm += [f"\t{op} {at}(%rsp), %{reg}" for op, reg, at in saved]
    return asm + [f"\taddq ${size}, %rsp", "\tretq"]


def redirect_asm(pe, redirects):
    """The exported table: count, then per replacement RVA, address and the exe function's first bytes. A function
    whose callers keep values in volatile registers is entered through one that saves them."""
    base = pe.OPTIONAL_HEADER.ImageBase
    asm, entry = ["\t.text"], {}
    for va, regs in kept_registers(pe, redirects).items():
        sym = next(s for a, s in redirects if a == va)
        entry[va] = name = f"t6_keep_registers_{va:X}"
        asm += [f"\t.globl {name}", f"\t.def {name}; .scl 2; .type 32; .endef", "\t.p2align 4", f"{name}:", f"\t.seh_proc {name}"]
        asm += _save_call(sym, regs)
        asm += ["\t.seh_endproc"]
    asm += ["\t.data", "\t.p2align 3", "\t.globl t6_redirects", "t6_redirects:", f"\t.quad {len(redirects)}"]
    for va, sym in redirects:
        head = pe.get_data(va - base, PROLOGUE)
        asm += [f"\t.quad {va - base:#x}", f'\t.quad "{entry.get(va, sym)}"', "\t.byte " + ", ".join(f"{b:#x}" for b in head)]
    asm += ["\t.globl t6_redirects_identity", "t6_redirects_identity:",
            f"\t.long {pe.FILE_HEADER.TimeDateStamp:#x}, {pe.OPTIONAL_HEADER.SizeOfImage:#x}"]
    return asm


# Leaf functions with no stack frame and hence no .pdata entry. The two builds share the instruction
# streams. Check the entire bodies through their final RET, normalising only the four RIP displacements
# for the SH constants, whose values are checked separately. Keep the branch-interior scan for every entry.
_LEAVES = {
    "Store_ComposeSkinMatrix": ({"t6mp_msstore": 0x140778D90, "t6zm_msstore": 0x1407768D0, "t6sp_msstore": 0x14061E9F0}, 536,
                                "55d33e999fe1084dd58099d299228df6f591a0cb79f23ccdda0a205cb4fc78be"),
    "R_CullBoxLeaf": ({"t6mp_msstore": 0x140756090, "t6zm_msstore": 0x140753BD0, "t6sp_msstore": 0x140609680}, 149,
                      "33b199127e539ff76377e6267525cb7d76c235bf18f330c1ff389d167133f616"),
    "R_EncodeLightingSH": ({"t6mp_msstore": 0x140755480, "t6zm_msstore": 0x140752FC0, "t6sp_msstore": 0x1405F8130}, 545,
                           "5e4510339a9056a007b72189d6c9923f65906e7f8364db0835aea4a443abd1a6"),
    "inflateReset": ({"t6mp_msstore": 0x1404B3410, "t6zm_msstore": 0x1404B3FE0, "t6sp_msstore": 0x140430BB0}, 95,
                     "24f13697f6ce0c173ce5f7732a29241ef9f5b5ccc6ff3b08a89d017034d5302f"),
    "vpx_codec_get_frame": ({"t6mp_msstore": 0x140003FA0, "t6zm_msstore": 0x140003FA0, "t6sp_msstore": 0x140003FA0}, 39,
                            "0352090ed2df87a05d60777c3b93389390377efc1183883f14bbaa9b32aaea73"),
    # up to and including the opcode of its final jump (to DB_FindXAssetHeader); the jump's distance follows
    "R_RegisterFont": ({"t6mp_msstore": 0x14071A780, "t6zm_msstore": 0x140718330, "t6sp_msstore": 0x1405C12F0}, 17,
                       "59e30d50bdb3e68efc5d1818616674a1d1389dfc2e72817183279a840666a139"),
    # up to its jump table; Zombies only (P0152)
    "DB_GetZonePriority": ({"t6zm_msstore": 0x140214510}, 383,
                           "da972895189e109b0a4257e879d0ed4530487ef48779afd52ba6efa05b6ba0ce"),
    "sub_140430860": ({"t6mp_msstore": 0x140430860, "t6zm_msstore": 0x140431B80}, 219,
                      "444daf95a223c5391af3d1528fd94551e8e656ae48c11806e9fa6061da5b7466"),
}
# Where a leaf's code refers to the game's data (the displacements): left out of its hash, as each build has its own
_DATA_REFS = {
    "sub_140430860": (2, 11, 35, 98, 113, 154, 164),
}


# The conversions have unwind records. Additionally require byte identity with the reviewed MP math,
# including the referenced 1.0 and negative-zero constants, on both builds.
_POSE_CONVERSIONS = {
    "Store_QuatToSkinMatrix": ({"t6mp_msstore": 0x140241470, "t6zm_msstore": 0x14023FC40, "t6sp_msstore": 0x1401F17F0}, 350,
                               "46320e3797217b229f3736b67a0b049c036040e60348c65738a7ef691cbc3d1e"),
    "Store_QuatToInverseSkinMatrix": ({"t6mp_msstore": 0x1402415D0, "t6zm_msstore": 0x14023FDA0, "t6sp_msstore": 0x1401F1950}, 490,
                                      "be5ac78811a8a053c82b333e99a1b512e9294e83926c64028726f7c7e490e1e3"),
}
_FLOAT_REFS = {
    "R_EncodeLightingSH": ((8, 16.0), (19, -16.0), (42, 2047.96875), (54, 0.5)),
    "Store_QuatToSkinMatrix": ((145, 1.0),),
    "Store_QuatToInverseSkinMatrix": ((105, 1.0), (248, -0.0)),
}


def verified_render_body(build, pe, sizes, va, sym):
    import struct
    import symbols

    name = symbols.scoped_name(sym)
    if name in _POSE_CONVERSIONS:
        addresses, length, digest = _POSE_CONVERSIONS[name]
        if sizes.get(va) != length:
            return False
    elif name in _LEAVES:
        addresses, length, digest = _LEAVES[name]
        if any(start < va + length and start + size > va for start, size in sizes.items()):
            return False
    else:
        return False
    if addresses.get(build) != va or length < PATCH_SIZE:
        return False
    rva = va - pe.OPTIONAL_HEADER.ImageBase
    code = bytearray(pe.get_data(rva, length))
    if len(code) != length:
        return False
    for offset, value in _FLOAT_REFS.get(name, ()):
        ref = rva + offset + 4 + struct.unpack_from("<i", code, offset)[0]
        if pe.get_data(ref, 4) != struct.pack("<f", value):
            return False
        code[offset:offset + 4] = bytes(4)
    for offset in _DATA_REFS.get(name, ()):
        code[offset:offset + 4] = bytes(4)
    return hashlib.sha256(code).hexdigest() == digest


def verified_brush_trace(build, pe, va, length):
    """Match the entire MP sweep, allowing only the four RIP-relative constants to move."""
    entries = {"t6mp_msstore": 0x140386BA0, "t6zm_msstore": 0x140386F70, "t6sp_msstore": 0x140351BA0}
    if entries.get(build) != va or length != 1002:
        return False
    rva = va - pe.OPTIONAL_HEADER.ImageBase
    code = bytearray(pe.get_data(rva, length))
    if len(code) != length:
        return False
    for offset, bits in [(35, 0xbf800000), (56, 0x3f800000), (109, 0x3e000000), (597, 0x7fffffff)]:
        ref = rva + offset + 4 + struct.unpack_from("<i", code, offset)[0]
        if pe.get_data(ref, 4) != struct.pack("<I", bits):
            return False
        code[offset:offset + 4] = bytes(4)
    return hashlib.sha256(code).hexdigest() == "588a88b35ab9c2712c440d9c29893824d3371a2d2f5d89c7c3d16cb17fec22e2"


# Libraries whose functions share a state only they understand: a build replaces all of a set it has, or none. (The
# campaign's inflateReset alone was zlib 1.4's, with 1.2.3's inflate reading its state: no fastfile loaded.)
_TOGETHER = (("inflate", "inflateReset"), ("deflate", "deflateInit_", "deflateEnd"),
             ("vpx_codec_dec_init_ver", "vpx_codec_decode", "vpx_codec_get_frame", "vpx_codec_destroy"),
             ("FLAC__stream_decoder_new", "FLAC__stream_decoder_init_stream", "FLAC__stream_decoder_process_single",
              "FLAC__stream_decoder_reset"),
             ("ecc_make_key", "ecc_free", "ecc_export", "ecc_import", "ecc_shared_secret"))


def check_together(redirects):
    import symbols
    replaced = {symbols.scoped_name(sym) for _, sym in redirects}
    for group in _TOGETHER:
        missing = [n for n in group if n not in replaced]
        if missing and len(missing) < len(group):
            sys.exit(f"{', '.join(n for n in group if n in replaced)} replaced without {', '.join(missing)}, which "
                     "read the same state")


def check_same_code(build, redirects, reviewed):
    """Every replaced function is the same code as Store MP's (equal once the addresses it refers to are masked), for
    which the replacement was written, or is listed as read against this build's code. An entry for a function that is
    the same, or isn't replaced, is stale."""
    sys.path.insert(0, str(ROOT / "tools" / "match"))
    import symbols
    import twins
    here, mp = (twins.Exe(ROOT / "originals" / f"{b}.exe") for b in (build, twins.REFERENCE))
    differ, stale = [], set(reviewed)
    for va, sym in redirects:
        name = symbols.scoped_name(sym)
        ref = symbols.resolve(twins.REFERENCE, sym)
        a, b = (ref[0] - twins.BASE if ref else None), va - twins.BASE
        n = mp.pdata.get(a) or here.pdata.get(b) or _LEAVES.get(name, (0, 0))[1]
        if a is not None and n:
            x, y = mp.masked(a, n), here.masked(b, n)
            if (x is not None and x == y) or (x is None and name in _LEAVES):
                continue
        if name in reviewed:
            stale.discard(name)
        else:
            differ.append(f"{name} {va:X}")
    if differ:
        sys.exit(f"{len(differ)} enhanced replacements were written for other code than {build}'s, and "
                 f"enhanced/{build}.tsv doesn't list them as reviewed:\n  " + "\n  ".join(differ))
    if stale:
        sys.exit(f"enhanced/{build}.tsv: reviewed entries for functions that are the same code or not replaced: "
                 + ", ".join(sorted(stale)))


def check_targets(build, exe_path, pe, redirects):
    """Each replaced exe function is at least PATCH_SIZE bytes (unwind records or a verified leaf) and no branch in the exe lands in
    its first PATCH_SIZE bytes past the entry."""
    import pefile
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXCEPTION"]])
    base = pe.OPTIONAL_HEADER.ImageBase
    sizes = {base + e.struct.BeginAddress: e.struct.EndAddress - e.struct.BeginAddress
             for e in getattr(pe, "DIRECTORY_ENTRY_EXCEPTION", [])}
    # A function whose prologue was split off (shrink-wrapping) has a short first .pdata entry followed directly by the
    # entries chained to it: the function's code runs on through them (analysis/<build>/pdata.tsv's part_of column).
    part_of = {}
    pdata = ROOT / "analysis" / build / "pdata.tsv"
    if pdata.exists():
        for line in pdata.read_text().splitlines()[1:]:
            va_, size_, parent = (line.split("\t") + ["", ""])[:3]
            if parent:
                part_of[int(va_, 16)] = int(parent, 16)

    def root(a):
        while a in part_of:
            a = part_of[a]
        return a

    def extent(va):
        end = va + sizes.get(va, 0)
        while end in sizes and root(end) == va:
            end += sizes[end]
        return end - va
    check_together(redirects)
    disasm = ROOT / "analysis" / build / "disasm"
    problems = []
    interiors = set()
    for va, sym in redirects:
        if sym == "Store_TraceThroughBrush" and not verified_brush_trace(build, pe, va, extent(va)):
            problems.append(f"{sym} {va:X}: sweep instructions or constants differ from Store MP")
        if (extent(va) < PATCH_SIZE or sym in _POSE_CONVERSIONS) and not verified_render_body(build, pe, sizes, va, sym):
            problems.append(f"{sym} {va:X}: no verified function entry of at least {PATCH_SIZE} bytes")
        interiors.update(range(va + 1, va + PATCH_SIZE))
    hits = []
    if interiors and disasm.is_dir():
        inside = "|".join(f"0x{a:x}" for a in interiors)
        branch = re.compile(rf"(?:J[A-Z]*|CALL)\s+(?:{inside})\b", re.IGNORECASE)
        for path in disasm.rglob("*.asm"):
            for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
                if branch.search(line):
                    hits.append(line.strip())
    elif interiors:
        branch = re.compile(r"\b(?:j\w+|callq?)\s+0x([0-9a-f]+)\b", re.IGNORECASE)
        with subprocess.Popen(["llvm-objdump", "-d", "--no-show-raw-insn", "--section=.text", str(exe_path)],
                              stdout=subprocess.PIPE, text=True) as scan:
            for line in scan.stdout:
                match = branch.search(line)
                if match and int(match[1], 16) in interiors:
                    hits.append(line.strip())
            if scan.wait():
                sys.exit(f"could not disassemble {exe_path} to check redirect targets")
    if hits:
        problems.append(f"the exe branches into the first {PATCH_SIZE} bytes of a redirect target:\n    "
                        + "\n    ".join(hits[:10]))
    if problems:
        sys.exit("enhanced replacements can't be patched in:\n  " + "\n  ".join(problems))


_MAP_LINE = re.compile(r"^\s*\w+:\w+\s+(\S+)\s+([0-9a-fA-F]{16})\s")


def check_reachable(dll, recon_map, hybrid_rows, roots):
    """No trap is reachable from the replacements. Follows direct calls and jumps, and any reference to the start of a
    function (thread procedures, window procedures), through the linked DLL; a thunk into the exe ends a path. A
    function that reaches a thread-local the build doesn't identify (build_recon.py's tls-trap rows) is a trap too."""
    at, addr = {}, {}
    for line in recon_map.read_text().splitlines():
        m = _MAP_LINE.match(line)
        if m:
            at[int(m.group(2), 16)] = m.group(1)
            addr.setdefault(m.group(1), int(m.group(2), 16))
    traps = {}
    for row in hybrid_rows:
        sym, kind = row.split("\t")[:2]
        if kind == "unresolved-function" and sym in addr:
            traps[addr[sym]] = sym
        elif kind == "unresolved-data" and f"t6x@{sym}" in addr:
            traps[addr[f"t6x@{sym}"]] = sym
        elif kind == "tls-trap" and sym in addr:  # a function reaching a thread-local the build doesn't identify
            traps[addr[sym]] = f"{sym} uses thread-local {row.split(chr(9))[2]}"
    starts = sorted(at)
    text = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", str(dll)], capture_output=True,
                          text=True, check=True).stdout
    # instructions go to the function (in the link map) they fall in: the DLL has no symbol table, so the
    # disassembler only labels exports. The build compiles one section per function, so the duplicates
    # /force:multiple loses are dropped (/opt:ref) and every byte of code belongs to a named function.
    import bisect
    body = {a: [] for a in starts}
    for line in text.splitlines():
        m = re.match(r"^\s*([0-9a-f]+):\s", line)
        if not m:
            continue
        i = bisect.bisect_right(starts, int(m.group(1), 16)) - 1
        if i >= 0:
            body[starts[i]].append(line)
    # direct branches, rip-relative references (# 0x...) and, with -mcmodel=large, the movabsq $address a call
    # through a register loads
    refs = re.compile(r"(?:callq|jmpq?|j\w+)\s+(?:0x)?([0-9a-f]+)\b|#\s+0x([0-9a-f]+)|\$0x([0-9a-f]+)")
    seen, stack, path = set(), [addr[r] for r in roots], {addr[r]: [r] for r in roots}
    hit = []
    while stack:
        f = stack.pop()
        if f in seen:
            continue
        seen.add(f)
        if f in traps:
            hit.append(" -> ".join(path[f]) + f"  (trap: {traps[f]})")
            continue
        for line in body.get(f, []):
            for a, b, c in refs.findall(line):
                t = int(a or b or c, 16)
                if t in traps and t not in seen:
                    path[t] = path[f] + [traps[t]]
                    stack.append(t)
                elif t in body and t != f and t not in seen:
                    path.setdefault(t, path[f] + [at.get(t, hex(t))])
                    stack.append(t)
    if hit:
        sys.exit("enhanced replacements reach code the build doesn't identify (it would crash in the game):\n  "
                 + "\n  ".join(hit))
    return sum(1 for f in seen if body.get(f))  # code, not the data it reads
