#!/usr/bin/env python3
"""Every model in the CI zones read by tools/assets/xmodel.py must satisfy the rules in docs/assets/models.md
(xmodel.check): bones after their parents, the base pose rebuilt from the local values as XModelCalcBasePose
computes it equal to the model's own baseMat, one skin weight list per vertex with bones inside the model and
weights that leave bone 0 a non-negative share, triangle indices inside the surface, unit normals.

    python3 tests/assets/test_xmodels.py <t6mp_msstore exe> <zone dir>

With --rust <t6zone binary>, also `t6zone model` must give the same models, value for value
(tools/assets/rust/t6zone, src/xmodel.rs).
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
import xmodel  # noqa: E402
from test_loaders import ZONES, fetch  # noqa: E402
from view import View  # noqa: E402
from views_check import diff  # noqa: E402

# Assets whose own data breaks a rule, measured (docs/assets/models.md): name -> the problem
KNOWN = {
    # common_mp: its local translations are all zero in the zone, its baseMat is not; it has no surfaces
    'viewmodel_hands_no_model': 'base pose differs from baseMat',
}


def main():
    args = sys.argv[1:]
    rust = None
    if '--rust' in args:
        i = args.index('--rust')
        rust = args[i + 1]
        del args[i:i + 2]
    exe, dest = args[0], Path(args[1])
    backing = load.image(exe)
    failed = 0
    for key, sha in ZONES.items():
        path = fetch(key, sha, dest)
        with open(path, 'rb') as f:
            _, data = fastfile.read_zone(f)
        v = View(load.ZoneLoad(data, backing).run())
        stats, bad = collections.Counter(), 0
        models = list(v.assets('xmodel'))
        for _, name, h, _ in models:
            m = xmodel.Model(v, h)
            stats['models'] += 1
            for i in range(m.num_surfs):
                a = m.surface_address(i)
                stats['rigid' if m._u('XSurface', 'vertListCount', a) else 'weighted'] += 1
                stats['vertices'] += m._u('XSurface', 'vertCount', a)
            problems = [p for p, _ in xmodel.check(m) if KNOWN.get(name) != p]
            if problems:
                bad += 1
                if bad <= 5:
                    print(f'FAIL {path.name}: {name}: {problems[:3]}')
        line = (f'{path.name}: {stats["models"]} models, {stats["rigid"]} rigid and {stats["weighted"]} weighted '
                f'surfaces, {stats["vertices"]} vertices')
        if rust and models:
            out = subprocess.run([rust, 'model', exe, str(path)], capture_output=True, text=True)
            if out.returncode:
                print(f'FAIL {path.name}: t6zone model failed: {out.stderr.strip()[-400:]}')
                bad += 1
            else:
                rs = [json.loads(ln) for ln in out.stdout.splitlines()]
                if len(rs) != len(models):
                    print(f'FAIL {path.name}: {len(rs)} models from Rust, {len(models)} from xmodel.py')
                    bad += 1
                for (_, name, h, _), r in zip(models, rs):
                    d = diff(json.loads(json.dumps(xmodel.Model(v, h).read())), r)
                    if d:
                        bad += 1
                        print(f'FAIL {path.name}: {name}: Rust differs at {d}')
                        break
                line += '; Rust identical' if not bad else ''
        print(('ok   ' if not bad else 'FAIL ') + line)
        failed += bad > 0
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
