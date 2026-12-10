#!/usr/bin/env python3
"""Every map's render geometry in the CI zones read by tools/assets/world.py must satisfy the rules in
docs/assets/maps.md (world.check): each surface's vertices fit in vd0 and vd1, the vertices its triangles use lie
in its bounds, normals decode to unit length with tangents perpendicular, binormal signs are +-1, lightmap UVs are
in [0, 1], every vertex of vd0 belongs to a surface, every static model has a model and orthonormal axes, and the light grid's rows give every entry exactly once, at
distinct points inside the grid, each naming coefficients that exist.

    python3 tests/assets/test_world.py <t6mp_msstore exe> <zone dir>

With --rust <t6zone binary>, also `t6zone world` must give the same world, value for value
(tools/assets/rust/t6zone, src/world.rs).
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
import world  # noqa: E402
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
        worlds = [h for _, _, h, _ in v.assets('gfx_map')]
        if not worlds:
            continue
        bad = 0
        rust_lines = None
        if rust:
            proc = subprocess.Popen([rust, 'world', exe, str(path)], stdout=subprocess.PIPE, text=True)
            rust_lines = (ln.rstrip('\n') for ln in proc.stdout)
        for h in worlds:
            w = world.World(v, h)
            problems, stats = world.check(w)
            if stats['vertices'] != w._u('GfxWorldDraw', 'vertexCount', w.draw):
                problems.append(('vertices outside every surface',
                                 (stats['vertices'], w._u('GfxWorldDraw', 'vertexCount', w.draw))))
            if problems:
                bad += 1
                print(f'FAIL {path.name}: {w.name()}: {dict(collections.Counter(p[0] for p in problems))} '
                      f'{problems[:3]}')
            line = (f'{path.name}: {w.name()}: {stats["surfaces"]} surfaces, {stats["triangles"]} triangles, '
                    f'{stats["vertices"]} vertices, {stats["static_models"]} static models, '
                    f'{stats["light_grid_points"]} light grid points')
            if rust_lines is not None and not bad:
                r = w.read()
                del r['surfaces']
                count = w.surface_count()
                for n in range(count + 1):
                    item = r if n == 0 else w.surface(n - 1)      # one at a time: a map's vertices are large
                    got = next(rust_lines, None)
                    d = 'missing' if got is None else diff(json.loads(json.dumps(item)), json.loads(got))
                    if d:
                        bad += 1
                        print(f'FAIL {path.name}: {"header" if n == 0 else f"surface {n - 1}"}: Rust differs at {d}')
                        break
                if not bad:
                    line += '; Rust identical'
            print(('ok   ' if not bad else 'FAIL ') + line)
        if rust_lines is not None:
            proc.stdout.close()
            if proc.wait():
                print(f'FAIL {path.name}: t6zone world exited with {proc.returncode}')
                bad += 1
        failed += bad > 0
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
