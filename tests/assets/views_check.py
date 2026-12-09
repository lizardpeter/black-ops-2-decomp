#!/usr/bin/env python3
"""The Rust views against view.py: every asset of each zone, read by tools/assets/view.py and by `t6zone view`
(tools/assets/rust/t6zone, src/view.rs), must give the same value, field for field (as parsed JSON; NaN equal to
NaN). Also checks that analysis/t6mp_msstore/assets/layouts_gen.rs is what generate_layouts_rust.py writes now.

    python3 tests/assets/views_check.py <t6mp_msstore exe> <zone dir> <t6zone binary>
"""
import json
import math
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools' / 'assets'))
sys.path.insert(0, str(ROOT / 'tools' / 'assets' / 'loaders'))
sys.path.insert(0, str(ROOT / 'tests' / 'assets'))
import fastfile  # noqa: E402
import generate_layouts_rust  # noqa: E402
import load  # noqa: E402
import view  # noqa: E402
from test_loaders import ZONES, fetch  # noqa: E402


def diff(a, b, path=''):
    """The path of the first difference, or None."""
    if isinstance(a, float) and isinstance(b, (int, float)) and not isinstance(b, bool):
        return None if a == b or (math.isnan(a) and isinstance(b, float) and math.isnan(b)) else path
    if isinstance(a, dict) and isinstance(b, dict):
        if set(a) != set(b):
            return f'{path} keys {sorted(set(a) ^ set(b))}'
        for k in a:
            d = diff(a[k], b[k], f'{path}.{k}')
            if d:
                return d
        return None
    if isinstance(a, list) and isinstance(b, list):
        if len(a) != len(b):
            return f'{path} length {len(a)} != {len(b)}'
        for i, (x, y) in enumerate(zip(a, b)):
            d = diff(x, y, f'{path}[{i}]')
            if d:
                return d
        return None
    return None if a == b and type(a) is type(b) else f'{path}: {a!r} != {b!r}'


def main():
    exe, dest, rust = sys.argv[1], Path(sys.argv[2]), sys.argv[3]
    failed = 0
    before = generate_layouts_rust.OUT.read_bytes()
    generate_layouts_rust.main()
    if generate_layouts_rust.OUT.read_bytes() != before:
        print('FAIL analysis/t6mp_msstore/assets/layouts_gen.rs is not what generate_layouts_rust.py writes: '
              'regenerate it (and rebuild t6zone)')
        failed += 1
    backing = load.image(exe)
    for key, sha in ZONES.items():
        path = fetch(key, sha, dest)
        with open(path, 'rb') as f:
            _, data = fastfile.read_zone(f)
        t0 = time.time()
        z = load.ZoneLoad(data, backing).run()
        v = view.View(z)
        py = []
        for kind, name, h, st in v.assets():
            if st is not None:
                py.append({'type': kind, 'name': name, 'data': v.asset(kind, h)})
        t1 = time.time()
        out = subprocess.run([rust, 'view', exe, str(path)], capture_output=True, text=True)
        t2 = time.time()
        if out.returncode:
            print(f'FAIL {path.name}: t6zone view failed: {out.stderr.strip()[-400:]}')
            failed += 1
            continue
        rs = [json.loads(line) for line in out.stdout.splitlines()]
        bad = 0
        if len(rs) != len(py):
            print(f'FAIL {path.name}: {len(rs)} assets from Rust, {len(py)} from view.py')
            bad += 1
        for a, b in zip(py, rs):
            d = diff(a, b)
            if d:
                bad += 1
                if bad <= 5:
                    print(f'FAIL {path.name}: {a["type"]} {a["name"]}: {d}')
        failed += bad > 0
        print(f'{"ok  " if not bad else "FAIL"} {path.name}: {len(py)} assets; view.py {t1 - t0:.1f} s, '
              f'Rust {t2 - t1:.2f} s' + (f'; {bad} differ' if bad else ''))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
