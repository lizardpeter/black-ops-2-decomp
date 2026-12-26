#!/usr/bin/env python3
"""Differential tests: every exported reconstructed function against the original, on the same inputs.

    python3 tests/differential/run.py [--build <id>] [--enhanced] [--check-records] [--coverage] [-k <name>]
                                      [--cases <file pattern>]

Builds the comparison for one build (default: the reference build, CoDMPServer_PC): its original exe and
build/<build>/recon.dll (tools/build_recon.py), mapped into one emulator (harness.py). Cases live in
tests/differential/test_*.py as CASES, keyed by a function's scoped plain name (`ClampChar`,
`create@bdPlatformSocket`), so one case serves the x86 servers and the x64 Store build alike:

    {"name": "ClampChar", "ret": "char", "inputs": [[-129], [0], ...]}
    {"name": "Com_HashKey", "ret": "int", "inputs": [{"args": [b"abc\\0", 3], "setup": fn(writer)}, ...],
     "fakes": {"Name": fn(mu)}, "observe": {"Name": "is"}, "builds": ["CoDMPServer_PC"],
     "imports": {"winmm.dll!mixerOpen": (fn(machine, mu), nargs)}}

An original with a custom calling convention (records/conventions.tsv) is called with it; the reconstruction always
takes the standard one.

A case whose `fakes` name a function the build doesn't identify yet is reported as blocked, not run. A case passes
when, for every input, both runs return the same value (floats compared bit for bit), leave the same
bytes in every buffer passed by pointer, write the same bytes to the images' globals, and make the same observed
calls. An input on which the original itself faults is skipped (and counted in the report, with the first fault); a case with
no usable input is untestable.

--enhanced tests build/<build>/enhanced/recon.dll instead: every function must still match the original except the
ones enhanced/ overrides, which tests/enhanced/ checks against their patches (records/patches.tsv).

--cases test_cscr_vm.py loads only those cases (the other functions are then listed as untested).

--coverage records which of each function's branch targets the inputs reach in the original (both sides of every
conditional jump, found by following its code from the entry) and writes build/<build>/coverage.tsv: a function whose
inputs miss a branch is only checked on the paths they take.
--check-records fails if records/functions.tsv claims `matches` (or `integrated`) for a function of this build that
did not pass here or in the native replay tests (build/<build>/replay-results.tsv, tests/replay/run.py). Results go to build/<build>/test-results.tsv.
"""
import importlib.util
import math
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(Path(__file__).parent))
import symbols  # noqa: E402
from harness import Image, Machine, original_exe  # noqa: E402

MATCHED = {"matches", "integrated"}
ASSERTS = True


def same(a, b):
    if isinstance(a, float) and isinstance(b, float):
        if math.isnan(a) and math.isnan(b):
            return True
        return struct.pack("<d", a) == struct.pack("<d", b)
    return a == b


def load_cases(files="test_*.py"):
    cases = {}
    for path in sorted(Path(__file__).parent.glob(files)):
        spec = importlib.util.spec_from_file_location(path.stem, path)
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        for case in getattr(mod, "CASES", []):
            if case["name"] in cases:
                sys.exit(f"{path.name}: a second case for {case['name']}")
            cases[case["name"]] = case
    return cases


def case_for(cases, symbol, name, build):
    """The case that tests a function in this build: the one with its decorated name, which tells overloads apart, or
    else the one with its plain name. One written for other builds doesn't hide the other (the server's
    Sys_IsMainThread and the Store's have a case each)."""
    for case in (cases.get(symbol), cases.get(name)):
        if case and (not case.get("builds") or build in case["builds"]):
            return case
    return None


class Canon:
    """Make addresses from the two images comparable: a reconstructed function -> the original it stands for, a
    hybrid-link thunk -> its target (x86 `push va; ret`, x64 `jmp [rip+slot]`), a string literal -> its text."""

    def __init__(self, m, recon, recon_to_orig):
        self.m, self.recon, self.recon_to_orig = m, recon, recon_to_orig

    def code(self, v):
        r = self.recon
        if not isinstance(v, int) or not r.base <= v < r.base + r.size:  # e.g. com.py's ("com", ...) entries
            return v
        if v in self.recon_to_orig:
            return self.recon_to_orig[v]
        try:
            code = bytes(self.m.mu.mem_read(v, 6))
        except Exception:
            return v
        if not r.x64 and code[0] == 0x68 and code[5] == 0xC3:
            return struct.unpack("<I", code[1:5])[0]
        if r.x64 and code[:2] == b"\xff\x25":
            return self.m._ptr(v + 6 + struct.unpack("<i", code[2:6])[0])
        return v

    def writes(self, writes):
        out, width = dict(writes), 8 if self.m.x64 else 4
        fmt = "<Q" if width == 8 else "<I"
        for a in sorted(writes):
            if a % width or any(a + i not in out for i in range(width)) or not isinstance(out[a], bytes):
                continue
            v = struct.unpack(fmt, b"".join(out[a + i] for i in range(width)))[0]
            c = self.code(v)
            if c != v:
                for i, byte in enumerate(struct.pack(fmt, c)):
                    out[a + i] = bytes([byte])
            elif any(lo <= v < hi for img in self.m.images for lo, hi in img.rdata):
                for i in range(1, width):
                    del out[a + i]
                out[a] = ("str", self.m.read_cstr(v))
        return out


def resolve_hooks(spec, build, m, recon, missing=None):
    """{name or address: x} -> {address: x}, hooking both copies when the reconstruction defines one. Names the
    original build doesn't identify go into `missing`."""
    out = {}
    for key, x in (spec or {}).items():
        if isinstance(key, int):
            out[key] = x
            continue
        if "!" in key:
            out[m.import_stub(key)] = x
            continue
        hit = symbols.resolve(build, key)
        if hit:
            out[hit[0]] = x
        elif not key.startswith("?"):
            # a plain name hooks every overload of the name in the original, as it does in the reconstruction
            # below: hooking only the first one found (Dvar_GetInt's int-handle overload, say) leaves the
            # original calling the real function while the reconstruction's call is faked
            hits = [va for s, (va, k) in symbols.table(build).items() if symbols.scoped_name(s) == key]
            for va in hits:
                out[va] = x
            if not hits and missing is not None:
                missing.append(key)
        elif missing is not None:
            missing.append(key)
        # exported copies, then copies linked in but not exported (Image.linked)
        for e, va in list(recon.exports.items()) + list(getattr(recon, "linked", {}).items()):
            # a decorated key hooks the reconstruction's copy with exactly that symbol (one overload, not every
            # function of the name); a plain key matches by scoped name, and as written as well, since scoped_name
            # reads a leading underscore as C decoration (_Dvar_RegisterFloat is the C++ name itself)
            if e == key if key.startswith("?") else symbols.scoped_name(e) in (symbols.scoped_name(key), key):
                if jump_target(m, va) not in out:  # a stub on the way to a hooked function: it would count twice
                    out[va] = x
    return out


def jump_target(m, va):
    """Where the linker's stub at va (jmp [rip + slot]) goes; None for anything else."""
    code = bytes(m.mu.mem_read(va, 6))
    if code[:2] != b"\xff\x25" or not m.x64:
        return None
    slot = va + 6 + int.from_bytes(code[2:], "little", signed=True)
    return int.from_bytes(m.mu.mem_read(slot, 8), "little")


def trap_at(fault):
    """The faulting instruction is a hybrid-link trap (ud2) for a symbol the build doesn't identify yet."""
    m = re.search(r"at ([0-9A-Fa-f]+)", fault)
    if not m:
        return False
    try:
        return bytes(MACHINE.mu.mem_read(int(m.group(1), 16), 2)) == b"\x0f\x0b"
    except Exception:
        return False


def recon_convention(symbol, nargs):
    """The reconstruction's own convention: standard, except a __thiscall member (this in ECX)."""
    if not MACHINE.x64 and re.search(r"@@[QAIEMU][AB]E", symbol):  # x64 has one convention, and its references are AE
        return ["ecx"] + ["stack"] * (nargs - 1)
    return None


def without_asserts(spec):
    """Hooks on Assert_MyHandler mean nothing in a build that compiled its asserts out (target.toml `asserts`)."""
    if ASSERTS or not spec:
        return spec
    return {k: v for k, v in spec.items() if k != "Assert_MyHandler"}


def branch_targets(m, va, size):
    """The function's branch targets: where each conditional jump goes, and its fall-through. Followed from the entry
    within [va, va + size); an indirect jump (a switch's table) ends the path, so its cases aren't counted."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64 if m.x64 else capstone.CS_MODE_32)
    md.detail = True
    code = bytes(m.mu.mem_read(va, size))
    targets, todo, done = set(), [va], set()
    while todo:
        a = todo.pop()
        while va <= a < va + size and a not in done:
            done.add(a)
            ins = next(md.disasm(code[a - va:a - va + 16], a), None)
            if ins is None:
                break
            nxt = a + ins.size
            g = set(ins.groups)
            if capstone.CS_GRP_RET in g or ins.mnemonic in ("int3", "ud2", "hlt"):
                break
            if capstone.CS_GRP_JUMP in g:
                dest = int(ins.op_str, 16) if ins.op_str.startswith("0x") else None
                if ins.mnemonic == "jmp":
                    if dest is not None and va <= dest < va + size:
                        a = dest
                        continue
                    break
                for t in (dest, nxt):
                    if t is not None and va <= t < va + size:
                        targets.add(t)
                        todo.append(t)
                break
            a = nxt
    return targets


def first_diff(a, b):
    """The index of the first call where two call lists differ (the shorter one's length if one is a prefix)."""
    return next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))


def main():
    build = sys.argv[sys.argv.index("--build") + 1] if "--build" in sys.argv else symbols.reference_build()
    only = sys.argv[sys.argv.index("-k") + 1] if "-k" in sys.argv else None
    # --part 2/4: the second quarter of the functions, by address. --check-records asks the same of the records, so the
    # parts together test, and check, all of them
    part, parts = map(int, sys.argv[sys.argv.index("--part") + 1].split("/")) if "--part" in sys.argv else (1, 1)
    assert 1 <= part <= parts, "--part"
    in_part = lambda va: int(va, 16) // 16 % parts == part - 1
    import store_globals
    store_globals.BUILD = build  # before the test modules load: their Store globals are this build's
    global ASSERTS
    ASSERTS = bool(symbols.build_spec(build).get("asserts"))
    enhanced = "--enhanced" in sys.argv
    coverage = "--coverage" in sys.argv
    sizes = {int(r["va"], 16): int(r["size"]) for r in symbols.read_tsv(ROOT / "analysis" / build / "functions.tsv")
             if r.get("size")} if coverage else {}
    cover_rows = []
    out = ROOT / "build" / build / ("enhanced" if enhanced else "")
    recon = Image(out / "recon.dll")
    m = Machine(Image(original_exe(build)), recon)
    global MACHINE
    MACHINE = m
    rows = symbols.read_tsv(out / "recon.symbols.tsv")
    # what the reconstruction calls in the original: a fake for a function it doesn't call in this build (code
    # compiled out for it, e.g. the server's warnings in the Store revision) can't block a case
    referenced = {symbols.scoped_name(r["symbol"]) for r in symbols.read_tsv(out / "hybrid.tsv")}
    export_name = (lambda s: s) if recon.x64 else (lambda s: s[1:] if s.startswith("_") else s)
    recon_to_orig = {recon.exports[export_name(r["symbol"])]: int(r["va"], 16) for r in rows
                     if r["va"] and export_name(r["symbol"]) in recon.exports}
    crt = [symbols.resolve(build, n) for n in ("__getptd", "__getptd_noexit", "___ptmbcinfo", "___ptlocinfo")]
    if not recon.x64 and all(crt):
        m.crt_thread_data([crt[0][0], crt[1][0]], crt[2][0], crt[3][0])
    canon = Canon(m, recon, recon_to_orig)
    conventions = symbols.conventions(build)
    cases = load_cases(sys.argv[sys.argv.index("--cases") + 1]) if "--cases" in sys.argv else load_cases()

    results, failed = [], 0
    for r in sorted(rows, key=lambda r: r["va"]):
        name = symbols.scoped_name(r["symbol"])
        if only and only not in name and only not in r["source"] or r["va"] and not in_part(r["va"]):
            continue
        if r["source"].startswith("enhanced/"):
            results.append([build, r["va"], r["symbol"], 0, "patched: tests/enhanced"])
            print(f"patched    {r['va']} {name}  ({r['source']}: tests/enhanced)")
            continue
        case = case_for(cases, r["symbol"], name, build)
        if case and build in case.get("by_build", {}):
            # per-build overrides: what a build inlined can't be faked or observed there
            case = dict(case, **case["by_build"][build])
        va, target = int(r["va"], 16), recon.exports.get(export_name(r["symbol"]))
        if case is None:
            results.append([build, r["va"], r["symbol"], 0, "untested: no case"])
            print(f"untested   {r['va']} {name}")
            continue
        missing = []
        fakes = resolve_hooks(without_asserts(case.get("fakes")), build, m, recon, missing)
        missing = [k for k in missing if symbols.scoped_name(k) in referenced or k in referenced]
        observe = resolve_hooks(without_asserts(case.get("observe")), build, m, recon)
        if missing:
            # the case replaces a function this build doesn't identify yet: the original would run the real one
            results.append([build, r["va"], r["symbol"], 0, f"blocked: needs {', '.join(missing)} identified"])
            print(f"blocked    {r['va']} {name}  (fakes {', '.join(missing)}: not identified in {build} yet)")
            continue
        # a case's import models are its own: the machine's standing models come back after it, so a later case
        # doesn't run an earlier case's model (test_cl_scrn_mp's logging atoi, say)
        standing_imports = dict(m._import_fns)
        for name_, (fn, nargs) in (case.get("imports") or {}).items():
            m.on_import(name_, (lambda f: lambda mu: f(m, mu))(fn), nargs)
        verdict, used = "pass", 0
        seen = set()
        cover = (seen, va, va + sizes[va]) if va in sizes else None
        skipped, first_fault = 0, None
        for index, inp in enumerate(case["inputs"]):
            if isinstance(inp, dict) and inp.get("builds") and build not in inp["builds"]:
                continue  # an input one build can't be compared on (the input's comment says why)
            args, setup = (inp["args"], inp.get("setup")) if isinstance(inp, dict) else (inp, None)
            want = m.call(va, args, case["ret"], setup, fakes, observe, convention=conventions.get(va), cover=cover)
            if isinstance(want[0], str) and want[0].startswith("fault"):
                skipped += 1  # the original itself crashes on this input: not a usable case
                first_fault = first_fault or f"{want[0]} (input {index})"
                continue
            got = m.call(target, args, case["ret"], setup, fakes, observe,
                         convention=recon_convention(r["symbol"], len(args)))
            # the emulator reports the trap's invalid instruction, or just stops there
            if isinstance(got[0], str) and trap_at(got[0]):
                verdict = "blocked: reaches a function not identified in this build yet (a trap)"
                break
            # the hooked function, and pointer-sized arguments (q), may be reconstructed code: map them back to the
            # original's. Integers (i) are values, even when they happen to fall inside the DLL's address range.
            got_calls = [c if not isinstance(c[0], int) else (canon.code(c[0]),) + tuple(canon.code(x) if k == "q" and isinstance(x, int) else x
                                                    for k, x in zip(observe.get(c[0], ""), c[1:])) for c in got[3]]
            used += 1
            ww, gw = canon.writes(want[2]), canon.writes(got[2])
            if not (same(want[0], got[0]) and want[1] == got[1] and ww == gw and want[3] == got_calls):
                diff = sorted(a for a in set(ww) | set(gw) if ww.get(a) != gw.get(a))[:6]
                verdict = (f"FAIL input {index} args={args!r}\n       original={want[0]!r} recon={got[0]!r} "
                           f"buffers_equal={want[1] == got[1]} writes_equal={ww == gw} calls_equal={want[3] == got_calls}"
                           + (f"\n       writes differ at {[(hex(a), ww.get(a), gw.get(a)) for a in diff]} "
                              "(address, original, recon)" if diff else "")
                           + "".join(f"\n       buffer {i}: original {a.hex()} recon {b.hex()}"
                                     for i, (a, b) in enumerate(zip(want[1], got[1])) if a != b)
                           + (f"\n       calls from #{first_diff(want[3], got_calls)}: original "
                              f"{want[3][first_diff(want[3], got_calls):][:4]!r}\n              recon    "
                              f"{got_calls[first_diff(want[3], got_calls):][:4]!r}" if want[3] != got_calls else ""))
                break
        if verdict == "pass" and not used:
            verdict = f"untestable: the original faults on all {len(case['inputs'])} inputs (first: {first_fault})"
        if cover is not None and verdict == "pass":
            targets = branch_targets(m, va, sizes[va])
            missed = sorted(targets - seen)
            cover_rows.append([r["va"], name, used, len(targets) - len(missed), len(targets),
                               " ".join(f"{a:X}" for a in missed)])
        m._import_fns = standing_imports
        failed += verdict != "pass" and not verdict.startswith("blocked")
        results.append([build, r["va"], r["symbol"], used, verdict.split("\n")[0]])
        tag = "ok  " if verdict == "pass" else ("UNTESTABLE" if verdict.startswith("untestable") else
                                                "blocked   " if verdict.startswith("blocked") else "FAIL")
        # skipped inputs are reported, so a missing fake (one that makes the original fault on part of the inputs)
        # shows instead of quietly shrinking the case
        print(f"{tag} {r['va']} {name}  ({used} cases"
              + (f"; {skipped} skipped, the original faults: first {first_fault}" if skipped and used else "") + ")"
              + ("" if verdict == "pass" else f"\n     {verdict}"))

    if coverage:
        (out / "coverage.tsv").write_text("va\tname\tinputs\treached\tbranch_targets\tmissed\n" +
                                          "".join("\t".join(map(str, x)) + "\n" for x in cover_rows))
        full = sum(1 for x in cover_rows if x[3] == x[4])
        print(f"coverage: {full} of {len(cover_rows)} passing functions reach every branch target "
              f"(build/{build}/coverage.tsv)")
    (out / "test-results.tsv").write_text("build\tva\tsymbol\tcases\tresult\n" +
                                          "".join("\t".join(map(str, x)) + "\n" for x in results))
    passed = {x[1] for x in results if x[4] == "pass"}
    # the native replay tests (tests/replay/run.py, run first) cover functions this harness can't reach yet
    replay = ROOT / "build" / build / "replay-results.tsv"
    if not enhanced and replay.exists():
        passed |= {r["va"] for r in symbols.read_tsv(replay) if r["result"] == "pass"}
    # and tools/match/twins.py (run first too) carries over what Store MP's tests established for the same code
    twins = ROOT / "build" / build / "twin-results.tsv"
    if not enhanced and twins.exists():
        passed |= {r["va"] for r in symbols.read_tsv(twins) if r["result"] == "pass"}
    if "--check-records" in sys.argv:
        for rec in symbols.read_tsv(ROOT / "records" / "functions.tsv"):
            ran = {x[1] for x in results} | passed  # with -k, only the functions that ran
            if rec["build"] == build and rec["status"] in MATCHED and rec["va"] not in passed and \
                    in_part(rec["va"]) and (not only or rec["va"] in ran):
                print(f"FAIL records claim {rec['status']} for {build}:{rec['va']} without a passing test")
                failed += 1
    print(f"{build}: {len(passed)} passed, {failed} failed, "
          f"{sum(1 for x in results if x[4].startswith('untested'))} without a case, "
          f"{sum(1 for x in results if x[4].startswith('blocked'))} blocked")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
