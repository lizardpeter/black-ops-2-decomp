#!/usr/bin/env python3
"""The generated readers against the reference: every zone loaded by the closures compiled at run time
(compiler.py, the engine tests/assets/test_loaders.py has held to the zones) and by the generated Python reader
(analysis/t6mp_msstore/assets/loaders_gen.py) must leave everything identical: the bytes read, the blocks used, the
assets and their pool copies, the script strings, the sizes the loaders gave each pointer field, the names asked for
and not found, and every 64 KiB page of memory (CRC-32, pages either engine touched).

With --rust <reader>, also the Rust reader (analysis/t6mp_msstore/assets/loaders_gen.rs, built by
tests/assets/rust_reader): it prints the same page hashes for a zone, which must match the Python reader's.

    python3 tests/assets/loaders_gen_check.py <t6mp_msstore exe> <zone dir> [--rust <reader binary>]

Also checks that the committed loaders_gen.py and loaders_gen.rs are what generate.py and generate_rust.py write now.
"""
import subprocess
import sys
import time
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools' / 'assets'))
sys.path.insert(0, str(ROOT / 'tools' / 'assets' / 'loaders'))
sys.path.insert(0, str(ROOT / 'tests' / 'assets'))
import fastfile  # noqa: E402
import load  # noqa: E402
import generate  # noqa: E402
import generate_rust  # noqa: E402
from test_loaders import ZONES, fetch  # noqa: E402


def pages(z):
    """CRC-32 of every page the load touched. Pages only read were created from the exe image or as zeros, so a
    page one engine created and the other did not compares as its initial contents."""
    return {p: zlib.crc32(bytes(z.mem.pages[p])) for p in z.mem.pages}


def state(z):
    return {
        'read': z.pos, 'used': z.used(), 'assets': z.assets, 'linked': z.linked,
        'script strings': z.script_strings, 'field sizes': z.field_sizes, 'allocations': z.allocations,
        'missing': z.missing, 'load defs': z.load_defs,
    }


def compare_pages(backing, a, b, what):
    """Pages either side touched; one only the other touched is compared as its initial contents."""
    def initial(p):
        init = backing(p, load.Mem.PAGE) if backing else None
        return zlib.crc32(bytes(init) if init else bytes(load.Mem.PAGE))
    bad = [p for p in sorted(set(a) | set(b))
           if (a[p] if p in a else initial(p)) != (b[p] if p in b else initial(p))]
    if bad:
        print(f'FAIL {what}: {len(bad)} pages differ, first {bad[0]:X}')
    return not bad


def up_to_date():
    ok = True
    for mod in (generate, generate_rust):
        before = mod.OUT.read_bytes() if mod.OUT.exists() else b''
        mod.main()
        if mod.OUT.read_bytes() != before:
            print(f'FAIL {mod.OUT.relative_to(ROOT)} is not what {Path(mod.__file__).name} writes: regenerate it')
            ok = False
    return ok


def main():
    args = sys.argv[1:]
    rust = None
    if '--rust' in args:
        i = args.index('--rust')
        rust = args[i + 1]
        del args[i:i + 2]
    exe, dest = args[0], Path(args[1])
    dest.mkdir(parents=True, exist_ok=True)
    failed = 0 if up_to_date() else 1
    backing = load.image(exe)
    for key, sha in ZONES.items():
        path = fetch(key, sha, dest)
        with open(path, 'rb') as f:
            _, data = fastfile.read_zone(f)
        t0 = time.time()
        ref = load.ZoneLoad(data, backing, generated=False).run()
        t1 = time.time()
        gen = load.ZoneLoad(data, backing, generated=True).run()
        t2 = time.time()
        ok = True
        a, b = state(ref), state(gen)
        for k in a:
            if a[k] != b[k]:
                print(f'FAIL {path.name}: {k} differs')
                ok = False
        pr, pg = pages(ref), pages(gen)
        ok &= compare_pages(backing, pr, pg, f'{path.name} (generated Python)')
        line = (f'{path.name}: {len(gen.assets)} assets, {len(pg)} pages; '
                f'closures {t1 - t0:.1f} s, generated {t2 - t1:.1f} s')
        if rust:
            t3 = time.time()
            out = subprocess.run([rust, exe, str(path)], capture_output=True, text=True)
            t4 = time.time()
            if out.returncode:
                print(f'FAIL {path.name}: the Rust reader failed: {out.stderr.strip()[-400:]}')
                ok = False
            else:
                pr_ = {}
                for ln in out.stdout.splitlines():
                    if ln.startswith('page '):
                        _, p, c = ln.split()
                        pr_[int(p, 16)] = int(c, 16)
                    elif ln.startswith('assets '):
                        if int(ln.split()[1]) != len(gen.assets):
                            print(f'FAIL {path.name}: the Rust reader loaded {ln.split()[1]} assets')
                            ok = False
                ok &= compare_pages(backing, pg, pr_, f'{path.name} (Rust)')
                line += f', Rust {t4 - t3:.2f} s'
        print(('ok   ' if ok else 'FAIL ') + line)
        failed += not ok
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
