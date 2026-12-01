#!/usr/bin/env python3
"""Load real Store zones with the translated loaders (tools/assets/loaders/load.py) and check them end to end.

    python3 tests/assets/test_loaders.py <t6mp_msstore exe> <zone dir>

The zones are fetched from R2 into <zone dir> (sha256 pinned below) unless already there. For each zone the game's
own loaders, decompiled and run as Python, must:
  - read the inflated zone exactly to its end (nothing left over, nothing read past it),
  - fill every block they write in order (all but block 0, the temp block they rewind) to exactly the size the
    zone's XFile header gives it,
  - load as many assets as the asset list holds, of the same types in the same order.
A loader that misreads one field puts every later read out of step, so these totals catch any mistranslation of a
loader the zone uses. The zones together use 30 of the 60 asset types (weapons, models, animations, materials, a whole map).

Then every asset is read through the named views (tools/assets/view.py). Each pointer field the loaders loaded must
hold a whole number of the predicted x64 element, except the fields in layout.STORE_DIFFERS; a new one fails.
"""
import hashlib
import sys
import urllib.parse
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools' / 'assets'))
sys.path.insert(0, str(ROOT / 'tools' / 'assets' / 'loaders'))
import fastfile  # noqa: E402
import load  # noqa: E402
import view  # noqa: E402
from layout import STORE_DIFFERS, Layouts  # noqa: E402
from zone import ASSET_TYPES, read_asset_list  # noqa: E402

R2 = 'https://r2.houseofkublai.com/'
ZONES = {
    'bo2/DUMP/zone/all/weapons.ff': '354dff2554aafa981cbbbca399178867bab7ecbaaf284695e3a197fee2dbec87',
    'bo2/DUMP/zone/all/code_post_gfx_mp.ff': '9ab4ca29e3e858b47a67cea44dd6812ed47f5e7494b586b91dc4ad90c9acc55b',
    'bo2/DUMP/zone/all/common_patch_mp.ff': '35b780f11734643b25f4bfa7d7f98561966335539e9f41f10af4ad48ada54b9d',
    'bo2/DUMP/zone/all/mp_hijacked.ff': 'f9e8c374d0892770c622f14a0891a4427094fcbd27ff65874084aac83fa2f387',
}


def fetch(key, sha, dest):
    out = dest / Path(key).name
    if not out.exists() or hashlib.sha256(out.read_bytes()).hexdigest() != sha:
        req = urllib.request.Request(R2 + urllib.parse.quote(key), headers={'User-Agent': 'black-ops-2-decomp/test'})
        with urllib.request.urlopen(req) as r:
            out.write_bytes(r.read())
    got = hashlib.sha256(out.read_bytes()).hexdigest()
    if got != sha:
        sys.exit(f'sha256 mismatch for {key}: {got}')
    return out


def main():
    exe, dest = sys.argv[1], Path(sys.argv[2])
    dest.mkdir(parents=True, exist_ok=True)
    backing = load.image(exe)
    layouts = Layouts()
    failed = 0
    for key, sha in ZONES.items():
        path = fetch(key, sha, dest)
        with open(path, 'rb') as f:
            _, data = fastfile.read_zone(f)
        expected = [t for t, _ in read_asset_list(data)['assets']]
        z = load.ZoneLoad(data, backing).run()
        got = [ASSET_TYPES[t] for t, _ in z.assets]
        used = z.used()
        problems = []
        if z.pos != len(data):
            problems.append(f'read {z.pos:#x} of {len(data):#x}')
        for i, (u, size) in enumerate(zip(used, z.block_sizes)):
            if i and u != size:
                problems.append(f'block {i}: used {u} of {size}')
        if got != expected:
            problems.append(f'assets differ from the list ({len(got)} loaded, {len(expected)} listed)')
        v = view.View(z, layouts)
        for kind, name, h, st in v.assets():
            if st is not None:
                v.asset(kind, h)
        for (s, f), (size, es) in sorted(v.mismatches.items()):
            if (s, f) not in STORE_DIFFERS:
                problems.append(f'{s}.{f}: {size} bytes loaded, not a whole number of {es}-byte elements')
        kinds = len(set(got))
        print(f'{"FAIL" if problems else "ok  "} {path.name}: {len(got)} assets of {kinds} types, '
              f'{len(data):,} bytes' + ('; ' + '; '.join(problems) if problems else ''))
        failed += bool(problems)
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
