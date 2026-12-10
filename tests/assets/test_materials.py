#!/usr/bin/env python3
"""Every material in the CI zones read by tools/assets/material.py must satisfy the rules in docs/assets/materials.md
(material.check): every texture's name hash resolves to a known name whose first and last characters are the ones
the material stores, every constant's stored name hashes to its hash, every pass has state bits, and every texture
and constant a pass's shaders read by name hash is in the material's tables. The name table itself must hash
without collisions.

    python3 tests/assets/test_materials.py <t6mp_msstore exe> <zone dir>

With --rust <t6zone binary>, also `t6zone material` must give the same materials, value for value
(tools/assets/rust/t6zone, src/material.rs).
"""
import collections
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools' / 'assets'))
sys.path.insert(0, str(ROOT / 'tools' / 'assets' / 'loaders'))
sys.path.insert(0, str(ROOT / 'tests' / 'assets'))
import fastfile  # noqa: E402
import load  # noqa: E402
import material  # noqa: E402
from test_loaders import ZONES, fetch  # noqa: E402
from view import View  # noqa: E402
from views_check import diff  # noqa: E402


def main():
    args = sys.argv[1:]
    rust = None
    if '--rust' in args:
        i = args.index('--rust')
        rust = args[i + 1]
        del args[i:i + 2]
    exe, dest = args[0], Path(args[1])
    failed = 0
    if len(material.TEXTURE_NAME) != len(material.TEXTURE_NAMES):
        print('FAIL two texture names share a hash')
        failed += 1
    backing = load.image(exe)
    for key, sha in ZONES.items():
        path = fetch(key, sha, dest)
        with open(path, 'rb') as f:
            _, data = fastfile.read_zone(f)
        v = View(load.ZoneLoad(data, backing).run())
        stats, bad = collections.Counter(), 0
        headers = material.materials(v)
        reads = []
        for h in headers:
            m = material.Material(v, h)
            r = m.read()
            reads.append(r)
            if r.get('stub'):
                stats['stubs'] += 1
                continue
            stats['materials'] += 1
            stats['textures'] += len(r['textures'])
            stats['techniques'] += len(r['techniques'] or ())
            problems = material.check(m)
            if problems:
                bad += 1
                if bad <= 5:
                    print(f'FAIL {path.name}: {r["name"]}: {problems[:3]}')
        line = (f'{path.name}: {stats["materials"]} materials ({stats["stubs"]} stubs), {stats["textures"]} textures, '
                f'{stats["techniques"]} techniques')
        if rust and headers:
            out = subprocess.run([rust, 'material', exe, str(path)], capture_output=True, text=True)
            if out.returncode:
                print(f'FAIL {path.name}: t6zone material failed: {out.stderr.strip()[-400:]}')
                bad += 1
            else:
                rs = [json.loads(ln) for ln in out.stdout.splitlines()]
                if len(rs) != len(reads):
                    print(f'FAIL {path.name}: {len(rs)} materials from Rust, {len(reads)} from material.py')
                    bad += 1
                for r, x in zip(reads, rs):
                    d = diff(json.loads(json.dumps(r)), x)
                    if d:
                        bad += 1
                        print(f'FAIL {path.name}: {r["name"]}: Rust differs at {d}')
                        break
                line += '; Rust identical' if not bad else ''
        print(('ok   ' if not bad else 'FAIL ') + line)
        failed += bad > 0
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
