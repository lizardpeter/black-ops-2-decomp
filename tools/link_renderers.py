#!/usr/bin/env python3
"""One enhanced DLL with every renderer in it (P0191; docs/enhanced-build.md, "Renderers").

    python3 tools/link_renderers.py --build t6mp_msstore <out.dll>

Each renderer has a build of the enhanced code of its own (tools/build_recon.py: the same sources, compiled for that
renderer), linked and checked as a DLL by itself. Here the objects of those links go into one: every symbol of a
renderer's objects gets the renderer's name after it, so the copies can't meet, and the link order (which decides
which definition wins, exe-first thunks included) stays each build's own. The renderers share nothing but the
operating system's imports and the exe's thread-local block, whose variables are at the exe's offsets for all.

Exports: t6_renderers (a bit per renderer, by r_renderer's value) and t6_redirects_<renderer> /
t6_redirects_identity_<renderer>, of which the loader (runtime/loader/xinput_proxy.c) writes one before the game runs.
Nothing chooses a renderer afterwards. Then the linked tables are compared with the ones in the renderers' own DLLs.
"""
import argparse
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RENDERERS = {"d3d11": (0, "enhanced"), "vulkan": (1, "enhanced-vulkan"), "d3d12": (2, "enhanced-d3d12")}
TRIPLE = "--target=x86_64-pc-windows-msvc"
ENTRY = 32  # a redirect: RVA, target, 16 bytes of the exe's
# the linker's own names, which it defines once for the image
LINKER = {"__ImageBase", "_load_config_used", "_tls_used", "@feat.00", "@comp.id"}


def run(*args):
    subprocess.run([str(a) for a in args], check=True)


def link_inputs(folder):
    """The renderer's link: its objects in order, and its import libraries."""
    lines = [line.strip().strip('"') for line in (folder / "link.rsp").read_text().splitlines()]
    files = [line for line in lines if not line.startswith("/") or Path(line).suffix in (".obj", ".lib")]
    files = [f for f in files if not f.startswith(("/export:", "/out:", "/map:"))]
    return [Path(f) for f in files if f.endswith(".obj")], [Path(f) for f in files if f.endswith(".lib")]


def symbols_of(objects):
    """(names defined, names used) by the objects' external symbols."""
    defined, used = set(), set()
    for i in range(0, len(objects), 200):
        out = subprocess.run(["llvm-nm", "--extern-only", *map(str, objects[i:i + 200])], check=True,
                             capture_output=True, text=True).stdout
        for line in out.splitlines():
            parts = line.split()
            if len(parts) == 3:
                defined.add(parts[2])
            elif len(parts) == 2 and len(parts[0]) == 1:
                used.add(parts[1])
    return defined, used


def renamed_objects(name, folder, work):
    """The renderer's objects with its name on every symbol the renderer defines, and its thread-local labels."""
    objects, libraries = link_inputs(folder)
    work.mkdir(parents=True, exist_ok=True)
    # the thread-local labels go into one section for all renderers (tls_object): SECREL offsets count from its start
    text = (folder / "hybrid.s").read_text()
    text, marker, tls = text.partition('\t.section .tls$, "dw"')
    (work / "hybrid.s").write_text(text)
    run("clang", TRIPLE, "-c", work / "hybrid.s", "-o", work / "hybrid.obj")
    objects = [work / "hybrid.obj" if o.name == "hybrid.obj" else o for o in objects]
    labels, at = [], None
    for line in tls.splitlines():
        if m := re.match(r"\t\.skip (\d+) - ", line):
            at = int(m.group(1))
        elif m := re.match(r'\t\.globl (".*")$', line):
            labels.append((at, m.group(1).strip('"')))
    size = at if marker else 0
    defined, _ = symbols_of(objects)
    defined |= {q for _, q in labels}
    defined -= LINKER
    table = work / "names.txt"
    table.write_text("".join(f"{s} {s}${name}\n" for s in sorted(defined)))
    out = []
    for i, obj in enumerate(objects):
        out.append(work / f"{i:04}_{obj.name}")
        run("llvm-objcopy", f"--redefine-syms={table}", obj, out[-1])
    return out, libraries, [(at, f"{q}${name}") for at, q in labels], size


def merged_asm(names, tls, tls_size):
    """The DLL's entry (each renderer's, which rebases its table of exe addresses), t6_renderers and the
    thread-local labels of all."""
    asm = ["\t.text", "\t.globl t6_entry", "\t.def t6_entry; .scl 2; .type 32; .endef", "t6_entry:", "\t.seh_proc t6_entry",
           "\tpushq %rbx", "\t.seh_pushreg %rbx", "\tsubq $32, %rsp", "\t.seh_stackalloc 32", "\t.seh_endprologue",
           "\tmovl %edx, %ebx"]
    for name in names:
        asm += ["\tmovl %ebx, %edx", f'\tcallq "t6_hybrid_entry${name}"']
    asm += ["\tmovl $1, %eax", "\taddq $32, %rsp", "\tpopq %rbx", "\tretq", "\t.seh_endproc"]
    asm += ["\t.data", "\t.p2align 2", "\t.globl t6_renderers", "t6_renderers:",
            f"\t.long {sum(1 << RENDERERS[n][0] for n in names)}"]
    if tls:
        asm += ['\t.section .tls$, "dw"', "t6_tls_start:"]
        for at, q in sorted(tls):
            asm += [f"\t.skip {at} - (. - t6_tls_start)", f'\t.globl "{q}"', f'"{q}":']
        asm += [f"\t.skip {tls_size} - (. - t6_tls_start)"]
    return "\n".join(asm) + "\n"


def exported(pe):
    return {(e.name or b"").decode(): e.address for e in pe.DIRECTORY_ENTRY_EXPORT.symbols}


def table_of(pe, start):
    """[(exe RVA, the replacement's RVA, the exe's bytes)] of a redirect table, and the exe it is for."""
    base = pe.OPTIONAL_HEADER.ImageBase
    count = struct.unpack("<Q", pe.get_data(start, 8))[0]
    rows = []
    for i in range(count):
        row = pe.get_data(start + 8 + ENTRY * i, ENTRY)
        rva, target = struct.unpack("<QQ", row[:16])
        rows.append((rva, target - base, row[16:]))
    return rows, pe.get_data(start + 8 + ENTRY * count, 8)


def names_at(link_map):
    """{RVA: names} from a link map."""
    names = {}
    for line in link_map.read_text().splitlines():
        if m := re.match(r"\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{16})\s", line):
            names.setdefault(int(m.group(2), 16) - 0x180000000, set()).add(m.group(1))
    return names


def check(dll, link_map, folders):
    import pefile
    merged = pefile.PE(str(dll))
    exports, merged_names = exported(merged), names_at(link_map)
    for name, folder in folders.items():
        own = pefile.PE(str(folder / "recon.dll"))
        want, identity = table_of(own, exported(own)["t6_redirects"])
        got, got_identity = table_of(merged, exports[f"t6_redirects_{name}"])
        own_names = names_at(folder / "recon.map")
        assert identity == got_identity and len(want) == len(got), f"{name}: another table"
        assert exports[f"t6_redirects_identity_{name}"] == exports[f"t6_redirects_{name}"] + 8 + ENTRY * len(got)
        for (rva, target, head), (rva2, target2, head2) in zip(want, got):
            expected = {f"{n}${name}" for n in own_names[target]}
            assert rva == rva2 and head == head2 and expected & merged_names[target2], (
                f"{name}: {rva:#x} goes to {sorted(merged_names.get(target2, []))}, not {sorted(expected)}")
        print(f"{name}: {len(got)} functions replaced, as in its own DLL")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", required=True)
    parser.add_argument("--renderers", default="d3d11,vulkan")
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    names = args.renderers.split(",")
    build = ROOT / "build" / args.build
    folders = {n: build / RENDERERS[n][1] for n in names}
    work = build / "renderers"
    objects, libraries, labels, size = [], {}, [], 0
    for name, folder in folders.items():
        own, libs, tls, tls_size = renamed_objects(name, folder, work / name)
        objects += own
        libraries |= {lib.name: lib for lib in libs}
        labels += tls
        size = max(size, tls_size)
    (work / "merged.s").write_text(merged_asm(names, labels, size))
    run("clang", TRIPLE, "-c", work / "merged.s", "-o", work / "merged.obj")
    link_map = work / "merged.map"
    arguments = ["/dll", "/nodefaultlib", "/Brepro", "/entry:t6_entry", "/base:0x180000000", "/dynamicbase", "/force:multiple",
                 f"/out:{args.out}", f"/map:{link_map}", "/export:t6_renderers,DATA",
                 *[f"/export:t6_redirects{part}_{n}=t6_redirects{part}${n},DATA" for n in names for part in ("", "_identity")],
                 *objects, work / "merged.obj", *libraries.values()]
    response = work / "link.rsp"
    response.write_text("\n".join(f'"{a}"' for a in arguments) + "\n")
    result = subprocess.run(["lld-link", f"@{response}"], capture_output=True, text=True)
    noise = [line for line in result.stderr.splitlines() if "duplicate symbol" not in line and not line.startswith(">>>") and line]
    if result.returncode or any("error" in line or "undefined" in line for line in noise):
        sys.exit("\n".join(noise[:40]))
    check(args.out, link_map, folders)
    print(f"{args.out}: {', '.join(names)}, {args.out.stat().st_size} bytes")


if __name__ == "__main__":
    main()
