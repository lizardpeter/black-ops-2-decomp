#!/usr/bin/env python3
"""tools/assets/store_assets.py: assets copied from a Store zone into a converted one.

    python tests/assets/test_store_assets.py <t6mp_msstore exe> <download dir of test_x86_to_store.py>

What the unreleased maps' pack gets from the Store's TranZit (zombies_dlc5.SHARED) goes into Steam's zm_transit_patch,
converted. The Store's own loaders read the zone to its end, and every asset is the original's field for field, down to
the shaders. What a copied asset refers to is a reference by name."""
import sys
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parent)]
sys.path[:0] = [str(Path(__file__).resolve().parents[2] / 'tools' / 'assets' / d) for d in ('.', 'loaders')]
import fastfile  # noqa: E402
import load  # noqa: E402
import store_assets  # noqa: E402
import test_script_to_store  # noqa: E402
import test_x86_to_store  # noqa: E402
import x86_to_store  # noqa: E402
import zombies_dlc5  # noqa: E402
from view import View  # noqa: E402

BASE = 'zm_transit_patch'


def headers(view, kind):
    return {view.asset_name(k, h): h for h, k in view.headers.items() if k == kind}


def plain(view, value):
    """A view's value with data given by address replaced by the data, and references to assets by their names."""
    if isinstance(value, dict):
        if 'blob' in value:
            return view.blob(int(value['blob'], 16), value['size'])
        return {k: v.lstrip(',') if k == 'name' and isinstance(v, str) else plain(view, v) for k, v in value.items()
                if k not in ('ref', 'unresolved', 'at')}
    return [plain(view, v) for v in value] if isinstance(value, (list, tuple)) else value


def techniques(view, header):
    field = next(f for f in view.L.struct('MaterialTechniqueSet').fields if f.name == 'techniques')
    out = []
    for i in range(field.type[2]):
        at = view.u64(header + field.offset + 8 * i)
        view.seen = set()       # each by itself: which one is described first differs
        out.append(plain(view, view.value(('struct', 'MaterialTechnique'), at, 12)) if at else None)
    return out


def main(exe, folder):
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    backing = load.image(exe)
    test_x86_to_store.fetch('store', folder)
    with (folder / 'store_zm_transit.ff').open('rb') as file:
        source = store_assets.Source(bytes(fastfile.read_zone(file)[1]), backing).run()
    shared = zombies_dlc5.SHARED['zm_transit']
    steam = test_script_to_store.fetch(f'zone/all/{BASE}.ff', test_script_to_store.ZONES[BASE][0],
                                       folder / f'steam_{BASE}.ff')
    alone = load.ZoneLoad(x86_to_store.convert(steam, BASE, backing), backing).run()
    zone = x86_to_store.convert(steam, BASE, backing, copies=[(kind, name, source) for kind, name in shared])
    ours = load.ZoneLoad(zone, backing).run()
    assert ours.pos == len(zone), 'the Store loaders did not read the zone to its end'
    for i, (used, size) in enumerate(zip(ours.used(), ours.block_sizes)):
        assert i in (0, 7) or used == size, f'block {i}: {used:#x} of {size:#x}'
    assert len(ours.assets) == len(alone.assets) + len(shared)
    a, b = View(ours), View(source)
    shaders = 0
    for kind, name in shared:
        mine, theirs = headers(a, kind)[name], headers(b, kind)[name]
        if kind == 'techset':
            x, y = techniques(a, mine), techniques(b, theirs)
            shaders += sum(t is not None for t in x)
        else:
            x, y = plain(a, a.asset(kind, mine)), plain(b, b.asset(kind, theirs))
        assert x == y, f'{kind} {name} differs'
    assert shaders == 4, shaders
    try:
        x86_to_store.convert(steam, BASE, backing, copies=[('image', 'not_there', source)])
    except KeyError:
        pass
    else:
        raise AssertionError('an asset the source does not have was copied')
    print(f'copied assets: {len(shared)} equal to the originals, {shaders} techniques with their shaders')


if __name__ == '__main__':
    main(*sys.argv[1:3])
