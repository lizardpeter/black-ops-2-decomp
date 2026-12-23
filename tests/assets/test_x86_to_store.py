#!/usr/bin/env python3
"""tools/assets/x86_to_store.py on a map uploaded in both forms: Steam's TranZit is converted, the Store's own loaders
read the result, and its assets are compared, by name, with the Store's TranZit.

    python tests/assets/test_x86_to_store.py <t6mp_msstore exe> <download dir>

The two games' zones are separate builds, so assets whose data was rebuilt or rebalanced differ (weapons, some
effects, rounding in collision trees). The types below hold data that did not change: every one must be equal, field
for field. Between them they cover pointers, unions, element offsets, shared strings and the path nodes."""
import gc
import hashlib
import sys
import urllib.request
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parents[2] / 'tools' / 'assets' / d) for d in ('.', 'loaders')]
import fastfile  # noqa: E402
import fastfile_encrypted  # noqa: E402
import gsc  # noqa: E402
import load  # noqa: E402
import script_to_store  # noqa: E402
import x86_to_store  # noqa: E402
from view import View  # noqa: E402

R2 = 'https://r2.houseofkublai.com/'
FILES = {
    'steam': ('bo2/zone/all/zm_transit.ff', 'a77b22580d701c7206134003fc89468028e8f7f3ae520d5aa53b437aa2a7c38d'),
    'store': ('bo2/DUMP/zone/all/zm_transit.ff', 'c27ac7ce9237992437e8040b7728d17e39c63baf619d2055a32272963935ea66'),
}
EQUAL = {'material': 404, 'game_map_mp': 1, 'com_map': 1, 'lightdef': 8, 'zbarrier': 5, 'tracer': 9, 'vehicle': 1,
         'footsteptable': 6}
SKIP = ('ref', 'unresolved', 'at', 'blob')      # described by address, or reached earlier


def fetch(which, folder):
    key, sha = FILES[which]
    path = folder / f'{which}_zm_transit.ff'
    if not path.exists():
        request = urllib.request.Request(R2 + key, headers={'User-Agent': 'black-ops-2-decomp/test'})
        with urllib.request.urlopen(request) as r:
            path.write_bytes(r.read())
    data = path.read_bytes()
    assert hashlib.sha256(data).hexdigest() == sha, f'{key}: sha256 {hashlib.sha256(data).hexdigest()}'
    return data


def differences(a, b, at, out):
    if isinstance(a, dict) and isinstance(b, dict):
        if any(k in a or k in b for k in SKIP):
            if a.get('count') != b.get('count'):
                out.append((at + ' count', a.get('count'), b.get('count')))
            return
        for k in a:
            differences(a[k], b.get(k), f'{at}.{k}', out)
    elif isinstance(a, list) and isinstance(b, list):
        if len(a) != len(b):
            out.append((at + ' length', len(a), len(b)))
        for i, (x, y) in enumerate(zip(a, b)):
            differences(x, y, f'{at}[{i}]', out)
    elif a != b and not (a != a and b != b):    # NaN equals NaN
        out.append((at, a, b))


def main(exe, folder):
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    backing = load.image(exe)
    steam = fetch('steam', folder)
    scripts = script_to_store.in_zone(fastfile_encrypted.read_zone(steam, 'zm_transit')['data'], 4)
    changed = next(iter(scripts))
    added = gsc.compile_script('added()\n{\n\twait 1;\n}\n', 'scripts/zm/added.gsc').bytes({'added'})
    zone = x86_to_store.convert(steam, 'zm_transit', backing, added={'scripts/zm/added.gsc': added},
                                edits={changed: lambda data: gsc.edit(data, ['scripts/zm/added'])})
    expected = {name: script_to_store.convert(data) for name, data in scripts.items()}
    expected[changed] = gsc.edit(expected[changed], ['scripts/zm/added'])
    assert script_to_store.in_zone(zone, 8) == {**expected, 'scripts/zm/added.gsc': added}
    gc.collect()
    ours = load.ZoneLoad(zone, backing).run()
    assert ours.pos == len(zone), 'the Store loaders did not read the converted zone to its end'
    for i, (used, size) in enumerate(zip(ours.used(), ours.block_sizes)):
        assert i in (0, 7) or used == size, f'block {i}: {used:#x} of {size:#x}'
    ours.mem.last_store.clear()
    theirs = load.ZoneLoad(fastfile.read_zone((folder / 'store_zm_transit.ff').open('rb'))[1]
                           if fetch('store', folder) else b'', backing).run()
    theirs.mem.last_store.clear()
    a, b = View(ours), View(theirs)
    failed = 0
    for kind, expected in EQUAL.items():
        store = {name: h for _, name, h, _ in b.assets(kind)}
        compared = 0
        for _, name, h, _ in a.assets(kind):
            if name not in store:
                continue
            out = []
            differences(a.asset(kind, h, 24), b.asset(kind, store[name], 24), kind, out)
            compared += 1
            if out:
                failed += 1
                print(f'{kind} {name}: {len(out)} differences, first {out[0]}')
        print(f'{kind}: {compared} compared')
        assert compared == expected, f'{kind}: {compared} compared, {expected} expected'
    assert not a.mismatches, a.mismatches
    if failed:
        sys.exit(f'{failed} converted assets differ from the Store\'s')
    print(f'x86 to Store: TranZit, {len(ours.assets)} assets read by the Store loaders, '
          f'{sum(EQUAL.values())} equal to the Store\'s')


if __name__ == '__main__':
    main(*sys.argv[1:3])
