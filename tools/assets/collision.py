#!/usr/bin/env python3
"""Map collision (clipMap_t) and entities (MapEnts) as neutral data: the reference reader the Forge importer ports
(docs/assets/collision.md has every rule and the code it comes from).

    python3 tools/assets/collision.py <t6mp_msstore exe> <map zone.ff> [--check]

Reads the clipMap_t the translated loaders loaded, through the Store's layouts: the clip materials, every brush
(bounds, contents, its six axial sides' flags, its other sides' planes and flags, and its corner vertices), the
triangle collision (vertices, triangles with their material and walkable edges), the submodels (each brush model's
bounds and brushes), the static models' collision placements, and the map's entities parsed from the entity string.
"""
import collections
import math
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent / 'loaders'))


def parse_entities(text):
    """The entity string: a list of { "key" "value" ... } blocks (G_ParseSpawnVars's format). Each entity is a list
    of [key, value] pairs in order (keys can repeat)."""
    out, cur, i, n = [], None, 0, len(text)
    while i < n:
        c = text[i]
        if c == '{':
            cur = []
            i += 1
        elif c == '}':
            out.append(cur)
            cur = None
            i += 1
        elif c == '"':
            j = text.index('"', i + 1)
            k = text.index('"', j + 1)
            m = text.index('"', k + 1)
            cur.append([text[i + 1:j], text[k + 1:m]])
            i = m + 1
        else:
            i += 1
    return out


class Collision:
    def __init__(self, view, header):
        self.v, self.h = view, header
        self.L = view.L
        self.info = self._at('clipMap_t', 'info', header)

    def _u(self, struct_name, name, a):
        t, at = self.v.field(struct_name, name, a)
        return self.v.value(t, at, 0) if t[0] != 'ptr' else self.v.u64(at)

    def _at(self, struct_name, name, a):
        return self.v.field(struct_name, name, a)[1]

    def _size(self, struct_name):
        return self.L.sizeof(('struct', struct_name))

    def _f(self, a, n):
        return list(struct.unpack(f'<{n}f', self.v.rd(a, 4 * n)))

    def _cstr(self, p):
        return self.v.cstr(p) if p else None

    def _asset(self, kind, p):
        if not p:
            return None
        if p in self.v.headers:
            return self.v.asset_name(kind, p)
        return self.v.placeholders.get(p, (None, None))[1]

    def name(self):
        return self._cstr(self._u('clipMap_t', 'name', self.h))

    def materials(self):
        n, table = self._u('ClipInfo', 'numMaterials', self.info), self._u('ClipInfo', 'materials', self.info)
        es = self._size('ClipMaterial')
        return [{'name': self._cstr(self._u('ClipMaterial', 'name', table + i * es)),
                 'surface_flags': self._u('ClipMaterial', 'surfaceFlags', table + i * es) & 0xFFFFFFFF,
                 'contents': self._u('ClipMaterial', 'contentFlags', table + i * es) & 0xFFFFFFFF}
                for i in range(n if table else 0)]

    def plane(self, p):
        return {'normal': self._f(self._at('cplane_s', 'normal', p), 3),
                'dist': self._f(self._at('cplane_s', 'dist', p), 1)[0]}

    def brush_count(self):
        return self._u('ClipInfo', 'numBrushes', self.info)

    def brush(self, i):
        """A brush: the convex volume inside its bounds (the six axial sides) and below every other side's plane
        (n·p <= dist). Its vertices are the volume's corners, which the map compiler stores."""
        a = self._u('ClipInfo', 'brushes', self.info) + i * self._size('cbrush_t')
        mins, maxs = self._f(self._at('cbrush_t', 'mins', a), 3), self._f(self._at('cbrush_t', 'maxs', a), 3)
        cf = struct.unpack('<6I', self.v.rd(self._at('cbrush_t', 'axial_cflags', a), 24))
        sf = struct.unpack('<6I', self.v.rd(self._at('cbrush_t', 'axial_sflags', a), 24))
        sides = []
        st = self._u('cbrush_t', 'sides', a)
        for k in range(self._u('cbrush_t', 'numsides', a) if st else 0):
            s = st + k * self._size('cbrushside_t')
            sides.append({**self.plane(self._u('cbrushside_t', 'plane', s)),
                          'contents': self._u('cbrushside_t', 'cflags', s) & 0xFFFFFFFF,
                          'surface_flags': self._u('cbrushside_t', 'sflags', s) & 0xFFFFFFFF})
        vt = self._u('cbrush_t', 'verts', a)
        nv = self._u('cbrush_t', 'numverts', a) if vt else 0
        verts = self._f(vt, 3 * nv) if nv else []
        return {
            'bounds': [mins, maxs],
            'contents': self._u('cbrush_t', 'contents', a) & 0xFFFFFFFF,
            # axial_cflags[2][3]: [0] the min side of x, y, z, [1] the max side
            'axial': [{'contents': cf[k], 'surface_flags': sf[k]} for k in range(6)],
            'sides': sides,
            'verts': [verts[k:k + 3] for k in range(0, len(verts), 3)],
        }

    def leaf_brush_node_brushes(self, node):
        """The brushes under a leaf-brush node (CM_TestInLeafBrushNode_r, server 006A4C60): a node with a positive
        leafBrushCount lists brushes; a negative count means the next node is a subtree too; any node that isn't a
        brush list splits on an axis into the nodes childOffset[0] and [1] after it."""
        table = self._u('ClipInfo', 'leafbrushNodes', self.info)
        count = self._u('ClipInfo', 'leafbrushNodesCount', self.info)
        es = self._size('cLeafBrushNode_s')
        out, stack, seen = [], [node], set()
        while stack:
            n = stack.pop()
            if n in seen or not 0 <= n < count:
                continue
            seen.add(n)
            a = table + n * es
            lbc = self._u('cLeafBrushNode_s', 'leafBrushCount', a)
            data = self._at('cLeafBrushNode_s', 'data', a)
            if lbc > 0:
                p = self.v.u64(data)
                out.extend(struct.unpack(f'<{lbc}H', self.v.rd(p, 2 * lbc)))
                continue
            if lbc < 0:
                stack.append(n + 1)
            c0, c1 = struct.unpack('<2H', self.v.rd(data + 8, 4))
            stack.extend([n + c0, n + c1])
        return out

    def triangles(self):
        """The triangle collision: vertices, and per triangle its three vertex indices, its clip material (from the
        AABB tree leaf whose partition holds it) and which of its edges are walkable."""
        vc, vt = self._u('clipMap_t', 'vertCount', self.h), self._u('clipMap_t', 'verts', self.h)
        tc, ti = self._u('clipMap_t', 'triCount', self.h), self._u('clipMap_t', 'triIndices', self.h)
        verts = self._f(vt, 3 * vc) if vc else []
        idx = struct.unpack(f'<{3 * tc}H', self.v.rd(ti, 6 * tc)) if tc else ()
        walk = self.v.rd(self._u('clipMap_t', 'triEdgeIsWalkable', self.h), (3 * tc + 7) // 8) if tc else b''
        material = [None] * tc
        for part, mat in self.partition_materials().items():
            pa = self._u('clipMap_t', 'partitions', self.h) + part * self._size('CollisionPartition')
            first = self._u('CollisionPartition', 'firstTri', pa)
            for t in range(first, first + self._u('CollisionPartition', 'triCount', pa)):
                material[t] = mat
        return {
            'verts': [verts[k:k + 3] for k in range(0, len(verts), 3)],
            'triangles': [{'indices': list(idx[3 * t:3 * t + 3]), 'material': material[t],
                           'walkable': [bool(walk[(3 * t + e) >> 3] >> ((3 * t + e) & 7) & 1) for e in range(3)]}
                          for t in range(tc)],
        }

    def partition_materials(self):
        """partition index -> clip material index, from the AABB tree's leaves (childCount 0: u is a partition)."""
        n, table = self._u('clipMap_t', 'aabbTreeCount', self.h), self._u('clipMap_t', 'aabbTrees', self.h)
        es = self._size('CollisionAabbTree')
        out = {}
        for i in range(n if table else 0):
            a = table + i * es
            if self._u('CollisionAabbTree', 'childCount', a) == 0:
                part = struct.unpack('<i', self.v.rd(self._at('CollisionAabbTree', 'u', a), 4))[0]
                out.setdefault(part, self._u('CollisionAabbTree', 'materialIndex', a))
        return out

    def submodels(self):
        """Each cmodel: bounds and the brushes under its leaf (0 is the world; the others are brush models that
        entities name as "*1", "*2"...). The world's brushes are found through all the leaves instead."""
        n, table = self._u('clipMap_t', 'numSubModels', self.h), self._u('clipMap_t', 'cmodels', self.h)
        es = self._size('cmodel_t')
        out = []
        for i in range(n if table else 0):
            a = table + i * es
            leaf = self._at('cmodel_t', 'leaf', a)
            out.append({'bounds': [self._f(self._at('cmodel_t', 'mins', a), 3), self._f(self._at('cmodel_t', 'maxs', a), 3)],
                        'radius': self._f(self._at('cmodel_t', 'radius', a), 1)[0],
                        'brushes': sorted(set(self.leaf_brush_node_brushes(
                            self._u('cLeaf_s', 'leafBrushNode', leaf)))) if i else None})
        return out

    def world_brushes(self):
        n, table = self._u('clipMap_t', 'numLeafs', self.h), self._u('clipMap_t', 'leafs', self.h)
        es = self._size('cLeaf_s')
        out = set()
        for i in range(n if table else 0):
            out.update(self.leaf_brush_node_brushes(self._u('cLeaf_s', 'leafBrushNode', table + i * es)))
        return sorted(out)

    def static_models(self):
        """Static models that collide: the model, its origin, scale and axes. The stored invScaledAxis is the inverse
        of the scaled placement: its rows are the axes' columns divided by the scale (the transpose, over scale), so
        axis[r][c] = invScaledAxis[c][r] × scale, with scale = 1 / |invScaledAxis[0]|."""
        n, table = self._u('clipMap_t', 'numStaticModels', self.h), self._u('clipMap_t', 'staticModelList', self.h)
        es = self._size('cStaticModel_s')
        out = []
        for i in range(n if table else 0):
            a = table + i * es
            inv = self._f(self._at('cStaticModel_s', 'invScaledAxis', a), 9)
            rows = [inv[0:3], inv[3:6], inv[6:9]]
            x, y, z = rows[0]      # a plain left-to-right sum, as the Rust port does (Python's sum() compensates)
            scale = 1 / math.sqrt(x * x + y * y + z * z) if any(rows[0]) else 0
            out.append({'model': self._asset('xmodel', self._u('cStaticModel_s', 'xmodel', a)),
                        'contents': self._u('cStaticModel_s', 'contents', a) & 0xFFFFFFFF,
                        'origin': self._f(self._at('cStaticModel_s', 'origin', a), 3),
                        'axis': [[rows[c][r] * scale for c in range(3)] for r in range(3)], 'scale': scale,
                        'bounds': [self._f(self._at('cStaticModel_s', 'absmin', a), 3),
                                   self._f(self._at('cStaticModel_s', 'absmax', a), 3)]})
        return out

    def entities(self):
        me = self._u('clipMap_t', 'mapEnts', self.h)
        if not me:
            return []
        text = self.v.rd(self._u('MapEnts', 'entityString', me), self._u('MapEnts', 'numEntityChars', me))
        return parse_entities(text.split(b'\0')[0].decode('latin-1'))

    def read(self):
        return {
            'name': self.name(),
            'materials': self.materials(),
            'brushes': [self.brush(i) for i in range(self.brush_count())],
            'world_brushes': self.world_brushes(),
            'submodels': self.submodels(),
            'triangles': self.triangles(),
            'static_models': self.static_models(),
            'entities': self.entities(),
        }


def check(c, eps=0.1):
    """What the collision must satisfy if the rules above are right: [(problem, detail)], and what was measured."""
    problems = []
    r = c.read()
    nb, nm = len(r['brushes']), len(r['materials'])
    dropped = no_verts = 0
    for i, b in enumerate(r['brushes']):
        lo, hi = b['bounds']
        short = False
        for p in b['verts']:
            if any(p[k] < lo[k] - eps or p[k] > hi[k] + eps for k in range(3)):
                problems.append(('brush vertex outside its bounds', i))
                break
            if any(sum(n * x for n, x in zip(s['normal'], p)) > s['dist'] + eps for s in b['sides']):
                problems.append(('brush vertex outside a side', i))
                break
            on = sum(abs(p[k] - lo[k]) <= eps for k in range(3)) + sum(abs(p[k] - hi[k]) <= eps for k in range(3))
            on += sum(abs(sum(n * x for n, x in zip(s['normal'], p)) - s['dist']) <= eps for s in b['sides'])
            short |= on < 3
        dropped += short
        if 0 < len(b['verts']) < 4:
            problems.append(('brush with one to three vertices', i))
        no_verts += not b['verts']
    covered = set(r['world_brushes'])
    for k, m in enumerate(r['submodels']):
        if k and any(not 0 <= x < nb for x in m['brushes']):
            problems.append(('submodel brush out of range', k))
        if k:
            covered.update(m['brushes'])
    if len(covered) != nb:
        problems.append(('brushes no leaf or submodel reaches', nb - len(covered)))
    t = r['triangles']
    nv = len(t['verts'])
    unreached = 0
    for k, tri in enumerate(t['triangles']):
        if any(not 0 <= x < nv for x in tri['indices']):
            problems.append(('triangle index out of range', k))
        if tri['material'] is None:
            unreached += 1
        elif not 0 <= tri['material'] < nm:
            problems.append(('triangle material out of range', k))
    for k, m in enumerate(r['static_models']):
        a = m['axis']
        if any(abs(sum(a[x][q] * a[y][q] for q in range(3)) - (x == y)) > 0.01 for x in range(3) for y in range(3)):
            problems.append(('static model axes not orthonormal', k))
        if m['model'] is None:
            problems.append(('static model without model', k))
    if not r['entities'] or dict(r['entities'][0]).get('classname') != 'worldspawn':
        problems.append(('first entity is not worldspawn', None))
    stats = {'brushes': nb, 'brushes_with_dropped_sides': dropped, 'brushes_without_verts': no_verts,
             'brush_verts': sum(len(b['verts']) for b in r['brushes']), 'triangles': len(t['triangles']),
             'triangles_no_tree_reaches': unreached, 'submodels': len(r['submodels']),
             'static_models': len(r['static_models']), 'entities': len(r['entities'])}
    return problems, stats


def main():
    import json
    import fastfile
    import load
    from view import View
    args = sys.argv[1:]
    backing = load.image(args[0])
    with open(args[1], 'rb') as f:
        _, data = fastfile.read_zone(f)
    v = View(load.ZoneLoad(data, backing).run())
    for kind in ('col_map_mp', 'col_map_sp'):
        for k, n, h, _ in v.assets(kind):
            c = Collision(v, h)
            if '--check' in args:
                problems, stats = check(c)
                print(c.name(), stats, dict(collections.Counter(p[0] for p in problems)), problems[:5])
            else:
                r = c.read()
                print(json.dumps({k: (r[k][:3] if isinstance(r[k], list) else r[k]) for k in r}, indent=1)[:5000])


if __name__ == '__main__':
    main()
