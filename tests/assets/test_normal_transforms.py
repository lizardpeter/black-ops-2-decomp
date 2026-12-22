#!/usr/bin/env python3
"""The layered surfaces' normal transforms: what a map stores, what its shaders read, and the enhanced build's
conversion between the two (records/bugs.tsv B0076, patches.tsv P0093, docs/assets/maps.md).

    python3 tests/assets/test_normal_transforms.py <t6mp_msstore exe> <zone dir or zone.ff ...>

Shaders: in every pass whose vertex declaration routes a normal transform, the vertex shader copies it unchanged and
the pixel shader uses it as the rows of a matrix, x' = dot(n, T.xy), y' = dot(n, T.zw), or not at all. One that read it
in the order it is stored would be broken by the conversion.

Geometry: each triangle's true matrix, from the base and the layer's UV directions, against the four bytes as stored
and as enhanced/gfx_d3d/r_bsp.cpp converts them (converted() below does the same). The bytes can only hold a turn and
a mirroring, once per vertex, so layers with sheared UVs and surfaces whose turn varies are never exact: the test asks
for the stored bytes to be wrong on every triangle, the converted ones right on most, and the determinant that tells
mirrored layers from plain ones to be near +-1 on every vertex.
"""
import collections
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
for p in ('tools/assets', 'tools/assets/loaders', 'tools/shaders', 'tests/assets'):
    sys.path.insert(0, str(ROOT / p))
import fastfile  # noqa: E402
import load  # noqa: E402
import material  # noqa: E402
import sm4  # noqa: E402
import world  # noqa: E402
from test_loaders import ZONES, fetch  # noqa: E402
from view import View  # noqa: E402

NORMAL_TRANSFORMS = (8, 9)  # MaterialStreamRouting sources NORMAL_TRANSFORM_0 and 1
FIRST_TEXCOORD = 5          # the stream destination of the vertex shader's TEXCOORD0
CLOSE = 0.1


def converted(b):
    x, y, z, w = (2 * v - 255 for v in b)
    return [255 - b[0], b[2], b[3], 255 - b[1]] if x * y - z * w < 0 else [b[0], b[2], b[3], b[1]]


def reads(operand, kind, register):
    return operand.type == kind and operand.immediate is None and operand.indices and operand.indices[0][0] == register


def transform_use(vs, ps, register):
    """How a pass uses the transform in vertex shader input `register`: 'rows', 'unused', or what is unexpected."""
    copies = [i for i in vs.code if any(reads(o, 'INPUT', register) for o in i.operands[1:])]
    if not copies:
        return 'unused'
    if len(copies) != 1 or copies[0].name.lower() != 'mov' or copies[0].operands[0].type != 'OUTPUT' \
            or copies[0].operands[0].mask != 15 or list(copies[0].operands[1].swizzle) != [0, 1, 2, 3]:
        return 'the vertex shader changes it'
    out = copies[0].operands[0].indices[0][0]
    at = [k for k, i in enumerate(ps.code) if any(reads(o, 'INPUT', out) for o in i.operands[1:])]
    if not at:
        return 'unused'
    unpack = ps.code[at[0]]
    if len(at) != 1 or unpack.name.lower() != 'mad' or list(unpack.operands[1].swizzle) != [0, 1, 2, 3]:
        return 'the pixel shader unpacks it another way'
    reg, uses = unpack.operands[0].indices[0][0], []
    live = [True] * 4  # which components of the unpacked register still hold the transform
    for i in ps.code[at[0] + 1:]:
        for o in i.operands[1:]:
            if reads(o, 'TEMP', reg):
                want = list(o.swizzle)[:2] if i.name.lower() == 'dp2' else list(o.swizzle)
                if any(live[c] for c in want):
                    uses.append((i.name.lower(), tuple(want), all(live[c] for c in want)))
        d = i.operands[0] if i.operands else None
        if d is not None and reads(d, 'TEMP', reg):
            live = [a and not d.mask >> c & 1 for c, a in enumerate(live)]
        if not any(live):
            break
    if uses and all(u in (('dp2', (0, 1), True), ('dp2', (2, 3), True)) for u in uses) and len(uses) == 2 \
            and uses[0] != uses[1]:
        return 'rows'
    return f'the pixel shader reads {uses}'


def shader_uses(v):
    out, seen = collections.Counter(), {}
    for h in material.materials(v):
        m = material.Material(v, h)
        ts = m.technique_set()
        if not ts or ts in seen:
            continue
        seen[ts] = True
        for k, technique in enumerate(material.TECHNIQUES):
            t = v.u64(m._at('MaterialTechniqueSet', 'techniques', ts) + 8 * k)
            for i in range(m._u('MaterialTechnique', 'passCount', t) if t else 0):
                p = m._at('MaterialTechnique', 'passArray', t) + i * m._size('MaterialPass')
                decl = m._u('MaterialPass', 'vertexDecl', p)
                if not decl:
                    continue
                raw = v.rd(decl, 40)  # streamCount and two flags, then from byte 8 {source, dest} pairs
                routes = [(raw[8 + 2 * j], raw[9 + 2 * j]) for j in range(raw[0])]
                routes = [r for r in routes if r[0] in NORMAL_TRANSFORMS]
                if not routes:
                    continue
                vs, ps = (sm4.Shader(m.program(technique, i, s)) for s in ('vertex', 'pixel'))
                for source, dest in routes:
                    regs = [e['register'] for e in vs.inputs
                            if e['name'] == 'TEXCOORD' and e['index'] == dest - FIRST_TEXCOORD]
                    use = transform_use(vs, ps, regs[0]) if regs else 'unused'
                    if use not in ('rows', 'unused'):
                        name = m._cstr(m._u('MaterialTechniqueSet', 'name', ts))
                        print(f'    {name} {technique}: {use}')
                        use = 'other'
                    out[use] += 1
    return out


def directions(p, uv):
    """The object-space directions of increasing u and v on a triangle, or None for a degenerate one."""
    e1, e2, a, b = p[1] - p[0], p[2] - p[0], uv[1] - uv[0], uv[2] - uv[0]
    d = a[0] * b[1] - a[1] * b[0]
    if abs(d) < 1e-7:
        return None
    u, v = (e1 * b[1] - e2 * a[1]) / d, (e2 * a[0] - e1 * b[0]) / d
    return None if min(np.linalg.norm(u), np.linalg.norm(v)) == 0 else (u, v)


def unit(x):
    return x / np.linalg.norm(x)


def geometry(w):
    """(errors of the stored bytes, errors of the converted ones, smallest |determinant|), an error per triangle and
    layer: the largest difference of a matrix element."""
    stored, fixed, det = [], [], 1.0
    for i in range(w.surface_count()):
        s = w.surface(i, False)
        fields = [f[0] for f in world.STREAM1[s['world_vert_format']][1]]
        layers = [k for k in (1, 2) if f'normal_transform{k}' in fields]
        if not layers:
            continue
        vertices = w.surface(i)['vertices']
        for tri in s['triangles'][:200]:
            q = [vertices[k] for k in tri]
            p = [np.array(x['position']) for x in q]
            base = directions(p, [np.array(x['uv']) for x in q])
            if base is None:
                continue
            n, t = (unit(sum(np.array(x[k]) for x in q)) for k in ('normal', 'tangent'))
            b = np.cross(n, t) * (1 if q[0]['binormal_sign'] > 0 else -1)
            for k in layers:
                uvs = [x['uv1'] if 'uv1' in x else x['uv12'][2 * k - 2:2 * k] for x in q]
                layer = directions(p, [np.array(x) for x in uvs])
                if layer is None:
                    continue
                u, v = unit(layer[0]), unit(layer[1])
                true = np.array([u @ t, v @ t, u @ b, v @ b])
                raw = [x[f'normal_transform{k}'] for x in q]
                for r in raw:
                    x, y, z, c = (v_ / 255 * 2 - 1 for v_ in r)
                    det = min(det, abs(x * y - z * c))
                for errors, values in ((stored, raw), (fixed, [converted(r) for r in raw])):
                    errors.append(np.abs(np.mean(np.array(values) / 255 * 2 - 1, axis=0) - true).max())
    return np.array(stored), np.array(fixed), det


def main():
    exe, rest = sys.argv[1], [Path(a) for a in sys.argv[2:]]
    paths = [p for p in rest if p.suffix == '.ff'] or [fetch(k, sha, rest[0]) for k, sha in ZONES.items()]
    backing, failed, maps = load.image(exe), 0, 0
    for path in paths:
        with open(path, 'rb') as f:
            _, data = fastfile.read_zone(f)
        v = View(load.ZoneLoad(data, backing).run())
        uses = shader_uses(v)
        bad = uses['other'] > 0
        line = f"{uses['rows']} passes read a normal transform as rows, {uses['unused']} don't use theirs, {uses['other']} other"
        for h in [h for h, k in v.headers.items() if k == 'gfx_map']:
            stored, fixed, det = geometry(world.World(v, h))
            close = lambda e: (e < CLOSE).mean()  # noqa: E731
            line += (f'; {len(stored)} triangle layers: stored bytes right on {close(stored):.1%} (median error '
                     f'{np.median(stored):.3f}), converted on {close(fixed):.1%} ({np.median(fixed):.3f}); '
                     f'|determinant| >= {det:.3f}')
            maps += 1
            bad |= len(stored) < 1000 or close(stored) > 0.01 or close(fixed) < 0.75 or np.median(fixed) > 0.02 \
                or det < 0.9 or not uses['rows']
        print(f"{'FAIL' if bad else 'ok  '} {Path(path).name}: {line}")
        failed += bad
    if not maps:
        print('FAIL no map in the zones')
    sys.exit(1 if failed or not maps else 0)


if __name__ == '__main__':
    main()
