#!/usr/bin/env python3
"""The layer rules in docs/assets/materials.md, checked against the shaders themselves: for every material in the
CI zones whose technique set names its layers (material.layers), the lit technique's pixel shader must use each
texture's channels as the name says (tools/shaders/channels.py traces where each sampled channel goes):

- every texture the name lists is sampled by the pass, and no layer texture it doesn't list is;
- a normal map (normal, detail): only x and y are read, and both are;
- a specular map: alpha sets the reflection probe's mip (gloss) and red, green, blue reach the colour;
- gloss in colour alpha (`x`): the colour map's alpha sets the probe's mip;
- layer 0 `alpha_test`: the colour map's alpha decides a discard; `blend`: it reaches the output alpha (unless it
  holds gloss: then the vertex colour's alpha does); `replace` with gloss elsewhere: it is not read;
- weapon camo (the pass also binds colorDetailMap, the camo pattern): layer 0's colour alpha is the camo mask and
  reaches the colour, whatever the blend letter;
- an occlusion map: with camo red, green and blue all reach the colour; without, green and blue do and red is not
  read; alpha never is;
- a layer over layer 0: `blend`, `alpha_test` and `add` weight it by its colour map's alpha, `multiply` doesn't
  read that alpha.

    python3 tests/assets/test_material_channels.py <t6mp_msstore exe> <zone dir>
"""
import collections
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools' / 'assets'))
sys.path.insert(0, str(ROOT / 'tools' / 'assets' / 'loaders'))
sys.path.insert(0, str(ROOT / 'tools' / 'shaders'))
sys.path.insert(0, str(ROOT / 'tests' / 'assets'))
import channels  # noqa: E402
import fastfile  # noqa: E402
import load  # noqa: E402
import material  # noqa: E402
from test_loaders import ZONES, fetch  # noqa: E402
from view import View  # noqa: E402


def problems(r, ch):
    """What in the lit pass's channel use contradicts the layers the technique set's name gives."""
    out = []
    bound = {a['name']: ch.get(a['texture'], {}) for a in r['techniques']['lit']['passes'][0]['textures']}
    listed = {name for layer in r['layers'] for name in layer['maps'].values()}
    layer_names = {material.LAYER_TEXTURE[k] + (str(i) if i else '') for k in material.LAYER_TEXTURE for i in range(4)}
    for name in listed - set(bound):
        out.append(f'{name} listed but not sampled')
    for name in (set(bound) & layer_names) - listed:
        out.append(f'{name} sampled but not listed')
    for layer in r['layers']:
        k, maps = layer['index'], layer['maps']
        for kind in ('normal', 'detail'):
            c = bound.get(maps.get(kind))
            if c and (c.get('z') or c.get('w') or not c.get('x') or not c.get('y')):
                out.append(f'{maps[kind]} reads {c}')
        c = bound.get(maps.get('specular'))
        if c and ('lod' not in c.get('w', ()) or not all('color' in c.get(x, ()) for x in 'xyz')):
            out.append(f'{maps["specular"]} reads {c}')
        occ = bound.get(maps.get('occlusion'))
        if occ is not None:
            # camo: red diffuse occlusion, green specular, blue shades the camo pattern; otherwise green specular,
            # blue diffuse and red unread
            want = 'xyz' if 'colorDetailMap' in bound else 'yz'
            if any('color' not in occ.get(x, ()) for x in want) or occ.get('w') or (want == 'yz' and occ.get('x')):
                out.append(f'{maps["occlusion"]} reads {occ}')
        color = bound.get(maps.get('color'), {})
        alpha = set(color.get('w', ()))
        if layer['gloss_in_color_alpha'] and 'lod' not in alpha:
            out.append(f'layer {k}: x but colour alpha {sorted(alpha)}')
        if k == 0 and 'colorDetailMap' in bound:
            # weapon camo: the colour alpha masks where the camo pattern (colorDetailMap) replaces the colour
            if 'color' not in alpha:
                out.append(f'camo: colour alpha {sorted(alpha)}')
        elif k == 0:
            want = {'alpha_test': 'discard', 'blend': 'alpha'}.get(layer['blend'])
            if want == 'alpha' and layer['gloss_in_color_alpha']:
                want = None      # the colour alpha is gloss; the output alpha is the vertex colour's
            if want and want not in alpha:
                out.append(f'layer 0 {layer["blend"]}: colour alpha {sorted(alpha)}')
            if (layer['blend'] == 'replace' and not layer['gloss_in_color_alpha'] and len(r['layers']) == 1
                    and alpha):
                out.append(f'layer 0 replace: colour alpha {sorted(alpha)}')
        elif layer['blend'] in ('blend', 'alpha_test', 'add') and not alpha:
            out.append(f'layer {k} {layer["blend"]}: colour alpha unused')
        elif layer['blend'] == 'multiply' and alpha:
            out.append(f'layer {k} multiply: colour alpha {sorted(alpha)}')
    return out


def main():
    exe, dest = sys.argv[1], Path(sys.argv[2])
    backing = load.image(exe)
    failed = 0
    for key, sha in ZONES.items():
        path = fetch(key, sha, dest)
        with open(path, 'rb') as f:
            _, data = fastfile.read_zone(f)
        v = View(load.ZoneLoad(data, backing).run())
        stats, bad, seen = collections.Counter(), 0, {}
        for h in material.materials(v):
            m = material.Material(v, h)
            r = m.read()
            if r.get('stub') or not r['layers'] or not r['techniques'] or 'lit' not in r['techniques']:
                continue
            stats['materials'] += 1
            prog = m.program('lit')
            if prog not in seen:
                seen[prog] = channels.channels(prog)
            p = problems(r, seen[prog])
            if p:
                bad += 1
                if bad <= 8:
                    print(f'FAIL {path.name}: {r["name"]} ({r["technique_set"]}): {p[:3]}')
        line = f'{path.name}: {stats["materials"]} layered lit materials, {len(seen)} distinct shaders'
        print(('ok   ' if not bad else 'FAIL ') + line)
        failed += bad > 0
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
