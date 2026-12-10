#!/usr/bin/env python3
"""Every map's collision and entities in the CI zones read by tools/assets/collision.py must satisfy the rules in
docs/assets/collision.md (collision.check): brush vertices lie inside the brush's bounds and every side's plane,
every brush is reached from a leaf or a submodel, triangle indices and materials are in range, static models have a
model and orthonormal axes, and the entity string parses with worldspawn first. A collision static model at the
same origin as a drawn static model of the same name (GfxWorld, tools/assets/world.py) must have the same axes and
scale: that checks the invScaledAxis rule.

    python3 tests/assets/test_collision.py <t6mp_msstore exe> <zone dir>

With --rust <t6zone binary>, also `t6zone collision` must give the same data, value for value
(tools/assets/rust/t6zone, src/collision.rs).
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
import collision  # noqa: E402
import math  # noqa: E402
import world  # noqa: E402
import fastfile  # noqa: E402
import load  # noqa: E402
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
    backing = load.image(exe)
    failed = 0
    for key, sha in ZONES.items():
        path = fetch(key, sha, dest)
        with open(path, 'rb') as f:
            _, data = fastfile.read_zone(f)
        v = View(load.ZoneLoad(data, backing).run())
        maps = [h for kind in ('col_map_mp', 'col_map_sp') for _, _, h, _ in v.assets(kind)]
        if not maps:
            continue
        bad = 0
        rust_lines = None
        if rust:
            out = subprocess.run([rust, 'collision', exe, str(path)], capture_output=True, text=True)
            if out.returncode:
                print(f'FAIL {path.name}: t6zone collision failed: {out.stderr.strip()[-400:]}')
                bad += 1
            rust_lines = iter(out.stdout.splitlines())
        for h in maps:
            c = collision.Collision(v, h)
            problems, stats = collision.check(c)
            if problems:
                bad += 1
                print(f'FAIL {path.name}: {c.name()}: {dict(collections.Counter(p[0] for p in problems))} '
                      f'{problems[:3]}')
            drawn = collections.defaultdict(list)
            for g in v.assets('gfx_map'):
                for m in world.World(v, g[2]).static_models():
                    drawn[m['model']].append(m)
            same = 0
            for k, m in enumerate(c.static_models()):
                for g in drawn.get(m['model'], ()):
                    if math.dist(g['origin'], m['origin']) < 0.1:
                        same += 1
                        if abs(g['scale'] - m['scale']) > 1e-3 or any(
                                abs(a - b) > 1e-3 for ra, rb in zip(g['axis'], m['axis']) for a, b in zip(ra, rb)):
                            bad += 1
                            print(f'FAIL {path.name}: static model {k} ({m["model"]}) placed unlike the drawn one')
                        break
            stats['static_models_drawn_at_the_same_place'] = same
            line = f'{path.name}: {c.name()}: ' + ', '.join(f'{v} {k}' for k, v in stats.items())
            if rust_lines is not None:
                got = next(rust_lines, None)
                d = 'missing' if got is None else diff(json.loads(json.dumps(c.read())), json.loads(got))
                if d:
                    bad += 1
                    print(f'FAIL {path.name}: Rust differs at {d}')
                else:
                    line += '; Rust identical'
            print(('ok   ' if not bad else 'FAIL ') + line)
        failed += bad > 0
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
