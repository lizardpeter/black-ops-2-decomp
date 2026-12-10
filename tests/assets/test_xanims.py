#!/usr/bin/env python3
"""Every animation in the test zones read by tools/assets/xanim.py must satisfy the rules in
docs/assets/animations.md (xanim.check): each of the eight data streams used exactly, as XAnimCalcParts walks them;
every bone with one rotation part and one translation part; key frame numbers 0 to numframes, ascending; the coarse
frame tables of long parts equal to every 256th frame number; unit quaternions; finite values.

    python3 tests/assets/test_xanims.py <t6mp_msstore exe> <zone dir> [--rust <t6zone binary>]

With --rust, `t6zone anim` must give the same animations, value for value (tools/assets/rust/t6zone, src/xanim.rs).
The zones are the CI ones with animations, and common_mp (4,233 animations: the only one with root motion, parts
over 255 frames and 16-bit frame numbers).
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
import xanim  # noqa: E402
from test_loaders import ZONES, fetch  # noqa: E402
from view import View  # noqa: E402
from views_check import diff  # noqa: E402

EXTRA = {
    'bo2/DUMP/zone/all/common_mp.ff': 'acabaef2c60f2df6d601cec67bf097281b340d1d7092affad5878933b524783d',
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
    for key, sha in {**ZONES, **EXTRA}.items():
        path = fetch(key, sha, dest)
        with open(path, 'rb') as f:
            _, data = fastfile.read_zone(f)
        v = View(load.ZoneLoad(data, backing).run())
        anims = list(v.assets('xanim'))
        if not anims:
            continue
        stats, problems, bad = collections.Counter(), collections.Counter(), 0
        reads = []
        for _, name, h, _ in anims:
            x = xanim.Anim(v, h)
            try:
                a = x.read()
            except xanim.AnimError as e:
                bad += 1
                print(f'FAIL {path.name}: {name}: {e}')
                reads.append({'name': name, 'error': str(e)})
                continue
            reads.append(a)
            stats['animations'] += 1
            stats['frames'] += a['numframes'] + 1
            stats['root motion'] += a['root_motion'] is not None
            for b in a['bones']:
                stats[b['rot']['type']] += 1
                stats[b['trans']['type']] += 1
                stats['keys'] += len(b['rot']['keys']) + len(b['trans']['keys'])
            found = xanim.check(x, a)
            for p, detail in found:
                problems[p] += 1
                if problems[p] <= 3:
                    print(f'FAIL {path.name}: {name}: {p} {detail}')
            bad += bool(found)
        line = f'{path.name}: ' + ', '.join(f'{v_} {k}' for k, v_ in stats.items())
        if rust:
            out = subprocess.run([rust, 'anim', exe, str(path)], capture_output=True, text=True)
            if out.returncode:
                print(f'FAIL {path.name}: t6zone anim failed: {out.stderr.strip()[-400:]}')
                bad += 1
            else:
                rs = [json.loads(ln) for ln in out.stdout.splitlines()]
                if len(rs) != len(reads):
                    print(f'FAIL {path.name}: {len(rs)} animations from Rust, {len(reads)} from xanim.py')
                    bad += 1
                differ = 0
                for a, r in zip(reads, rs):
                    d = diff(json.loads(json.dumps(a)), r)
                    if d:
                        differ += 1
                        if differ <= 3:
                            print(f'FAIL {path.name}: {a["name"]}: Rust differs at {d}')
                bad += differ
                line += '; Rust identical' if not differ else f'; Rust differs on {differ}'
        print(('ok   ' if not bad else 'FAIL ') + line)
        failed += bad > 0
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
