#!/usr/bin/env python3
"""Map render geometry (GfxWorld) as neutral data: the reference reader the Forge importer ports
(docs/assets/maps.md has every rule and the code it comes from).

    python3 tools/assets/world.py <t6mp_msstore exe> <map zone.ff> [--check] [--obj out.obj]

Reads the GfxWorld the translated loaders (tools/assets/loaders/load.py) loaded, through the Store's layouts: the
surfaces (material, lightmap, reflection probe, triangles), their vertices decoded as the world vertex shaders decode
them, the static model placements, the lightmaps and reflection probes, and the sun. --obj writes the surfaces as a
Wavefront OBJ (positions, UVs, normals; one group per material) for looking at.
"""
import math
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent / 'loaders'))

# World surfaces draw with vertex declaration 4 + techniqueSet.worldVertFormat when the technique's flags have bit 3
# (R_DrawBspDrawSurfsLit, rb_tess_store.cpp), stream 0 from vd0 and stream 1 from vd1 (R_SetStreamsForBspSurface
# 140776890). Stream 0 is the same 36 bytes for every format (VERTDECL_PACKED_WORLD, Store table 1409182F0):
# POSITION float4 (xyz, then the binormal sign) at 0, COLOR RGBA8 at 16, TEXCOORD_0 half2 at 20, NORMAL and TANGENT
# R10G10B10A2 at 24 and 28, TEXCOORD_1 (lightmap) R16G16_UNORM at 32. Stream 1 holds the extra layers' UVs and normal
# transforms; per worldVertFormat: (stride, [(field, offset, kind)]).
STRIDE0 = 36
STREAM1 = [
    (0, []),
    (4, [('uv1', 0, 'half2')]),
    (8, [('uv1', 0, 'half2'), ('normal_transform1', 4, 'rgba8')]),
    (8, [('uv12', 0, 'half4')]),
    (12, [('uv12', 0, 'half4'), ('normal_transform1', 8, 'rgba8')]),
    (16, [('uv12', 0, 'half4'), ('normal_transform1', 8, 'rgba8'), ('normal_transform2', 12, 'rgba8')]),
    (12, [('uv12', 0, 'half4'), ('uv3', 8, 'half2')]),
    (16, [('uv12', 0, 'half4'), ('uv3', 8, 'half2'), ('normal_transform1', 12, 'rgba8')]),
    (20, [('uv12', 0, 'half4'), ('uv3', 8, 'half2'), ('normal_transform1', 12, 'rgba8'),
          ('normal_transform2', 16, 'rgba8')]),
    (16, [('uv12', 0, 'half4'), ('uv34', 8, 'half4')]),
    (20, [('uv12', 0, 'half4'), ('uv34', 8, 'half4'), ('normal_transform1', 16, 'rgba8')]),
    (24, [('uv12', 0, 'half4'), ('uv34', 8, 'half4'), ('normal_transform1', 16, 'rgba8'),
          ('normal_transform2', 20, 'rgba8')]),
]


# GfxLightType (server enum GFX_LIGHT_TYPE_*)
LIGHT_TYPES = ['none', 'dir', 'spot', 'spot_square', 'spot_round', 'omni', 'dir_shadowmap', 'spot_shadowmap',
               'spot_square_shadowmap', 'spot_round_shadowmap', 'omni_shadowmap']


def unpack_normal(word):
    """A world NORMAL or TANGENT: R10G10B10A2_UNORM, which the vertex shaders turn back into signed values
    (v < 0.5 ? 2v : 2v - 2 per channel, then the object matrix and a normalize)."""
    out = []
    for i in range(3):
        u = ((word >> (10 * i)) & 0x3FF) / 1023.0
        out.append(2 * u if u < 0.5 else 2 * u - 2)
    return out


def rgba8(word):
    return [(word >> (8 * i)) & 0xFF for i in range(4)]


class World:
    def __init__(self, view, header):
        self.v, self.h = view, header
        self.L = view.L
        self.draw = self._at('GfxWorld', 'draw', header)
        self.dpvs = self._at('GfxWorld', 'dpvs', header)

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
        return self._cstr(self._u('GfxWorld', 'name', self.h))

    # vertices -----------------------------------------------------------------------------------------------------

    def vd(self, n):
        return self.v.u64(self._at('GfxWorldVertexData0' if n == 0 else 'GfxWorldVertexData1', 'data',
                                   self._at('GfxWorldDraw', f'vd{n}', self.draw)))

    def vertex(self, offset0, i):
        """Stream 0's vertex i after the byte offset offset0."""
        b = self.v.rd(self.vd(0) + offset0 + STRIDE0 * i, STRIDE0)
        x, y, z, sign = struct.unpack_from('<4f', b, 0)
        color, = struct.unpack_from('<I', b, 16)
        u, v = struct.unpack_from('<2e', b, 20)
        n, t = struct.unpack_from('<2I', b, 24)
        lu, lv = struct.unpack_from('<2H', b, 32)
        return {'position': [x, y, z], 'binormal_sign': sign, 'color': rgba8(color), 'uv': [u, v],
                'normal': unpack_normal(n), 'tangent': unpack_normal(t), 'lightmap_uv': [lu / 65535.0, lv / 65535.0]}

    def layer_vertex(self, fmt, offset1, i):
        stride, fields = STREAM1[fmt]
        if not stride:
            return {}
        b = self.v.rd(self.vd(1) + offset1 + stride * i, stride)
        out = {}
        for name, off, kind in fields:
            if kind == 'half2':
                out[name] = list(struct.unpack_from('<2e', b, off))
            elif kind == 'half4':
                out[name] = list(struct.unpack_from('<4e', b, off))
            else:
                out[name] = rgba8(struct.unpack_from('<I', b, off)[0])
        return out

    # surfaces -----------------------------------------------------------------------------------------------------

    def surface_count(self):
        return self._u('GfxWorld', 'surfaceCount', self.h)

    def surface_header(self, i):
        return self._u('GfxWorldDpvsStatic', 'surfaces', self.dpvs) + i * self._size('GfxSurface')

    def surface(self, i, vertices=True):
        s = self.surface_header(i)
        tris = self._at('GfxSurface', 'tris', s)
        tri_count = self._u('srfTriangles_t', 'triCount', tris)
        base = self._u('srfTriangles_t', 'baseIndex', tris)
        ib = self._u('GfxWorldDraw', 'indices', self.draw)
        indices = list(struct.unpack(f'<{3 * tri_count}H', self.v.rd(ib + 2 * base, 6 * tri_count)))
        mat = self._u('GfxSurface', 'material', s)
        ts = self._u('Material', 'techniqueSet', mat) if mat and mat in self.v.headers else 0
        fmt = self._u('MaterialTechniqueSet', 'worldVertFormat', ts) if ts else 0
        o0 = self._u('srfTriangles_t', 'vertexDataOffset0', tris)
        o1 = self._u('srfTriangles_t', 'vertexDataOffset1', tris)
        count = max(indices) + 1 if indices else 0
        bounds = self._f(self._at('GfxSurface', 'bounds', s), 6)
        out = {
            'material': self._asset('material', mat),
            'lightmap': self._u('GfxSurface', 'lightmapIndex', s),
            'reflection_probe': self._u('GfxSurface', 'reflectionProbeIndex', s),
            'primary_light': self._u('GfxSurface', 'primaryLightIndex', s),
            'flags': self._u('GfxSurface', 'flags', s),
            'bounds': [bounds[:3], bounds[3:]],
            'world_vert_format': fmt,
            'vertex_offsets': [o0, o1],
            'vertex_count': count,
            'triangles': [indices[k:k + 3] for k in range(0, len(indices), 3)],
        }
        if vertices:
            out['vertices'] = [{**self.vertex(o0, j), **self.layer_vertex(fmt, o1, j)} for j in range(count)]
        return out

    # everything else ----------------------------------------------------------------------------------------------

    def static_models(self):
        n = self._u('GfxWorldDpvsStatic', 'smodelCount', self.dpvs)
        table = self._u('GfxWorldDpvsStatic', 'smodelDrawInsts', self.dpvs)
        out = []
        for i in range(n):
            a = table + i * self._size('GfxStaticModelDrawInst')
            p = self._at('GfxStaticModelDrawInst', 'placement', a)
            axis = self._f(self._at('GfxPackedPlacement', 'axis', p), 9)
            out.append({
                'model': self._asset('xmodel', self._u('GfxStaticModelDrawInst', 'model', a)),
                'origin': self._f(self._at('GfxPackedPlacement', 'origin', p), 3),
                'axis': [axis[0:3], axis[3:6], axis[6:9]],
                'scale': self._f(self._at('GfxPackedPlacement', 'scale', p), 1)[0],
                'cull_dist': self._f(self._at('GfxStaticModelDrawInst', 'cullDist', a), 1)[0],
                'flags': self._u('GfxStaticModelDrawInst', 'flags', a),
                'reflection_probe': self._u('GfxStaticModelDrawInst', 'reflectionProbeIndex', a),
                'primary_light': self._u('GfxStaticModelDrawInst', 'primaryLightIndex', a),
            })
        return out

    def lightmaps(self):
        n = self._u('GfxWorldDraw', 'lightmapCount', self.draw)
        table = self._u('GfxWorldDraw', 'lightmaps', self.draw)
        es = self._size('GfxLightmapArray')
        return [{'primary': self._asset('image', self._u('GfxLightmapArray', 'primary', table + i * es)),
                 'secondary': self._asset('image', self._u('GfxLightmapArray', 'secondary', table + i * es))}
                for i in range(n if table else 0)]

    def reflection_probes(self):
        n = self._u('GfxWorldDraw', 'reflectionProbeCount', self.draw)
        table = self._u('GfxWorldDraw', 'reflectionProbes', self.draw)
        es = self._size('GfxReflectionProbe')
        return [{'origin': self._f(self._at('GfxReflectionProbe', 'origin', table + i * es), 3),
                 'image': self._asset('image', self._u('GfxReflectionProbe', 'reflectionImage', table + i * es))}
                for i in range(n if table else 0)]

    def brush_models(self):
        n = self._u('GfxWorld', 'modelCount', self.h)
        table = self._u('GfxWorld', 'models', self.h)
        es = self._size('GfxBrushModel')
        out = []
        for i in range(n if table else 0):
            a = table + i * es
            b = self._f(self._at('GfxBrushModel', 'bounds', a), 6)
            out.append({'bounds': [b[:3], b[3:]], 'surface_count': self._u('GfxBrushModel', 'surfaceCount', a),
                        'first_surface': self._u('GfxBrushModel', 'startSurfIndex', a)})
        return out

    def sun(self):
        light = self._u('GfxWorld', 'sunLight', self.h)
        parse = self._at('GfxWorld', 'sunParse', self.h)
        return {'name': self.v.rd(parse, 64).split(b'\0')[0].decode('latin-1'),
                'dir': self._f(self._at('GfxLight', 'dir', light), 3) if light else None,
                'color': self._f(self._at('GfxLight', 'color', light), 3) if light else None}

    def primary_lights(self):
        """The map's primary lights: ComWorld.primaryLights (the zone's com_map asset), indexed by
        GfxSurface.primaryLightIndex and GfxStaticModelDrawInst.primaryLightIndex. Every field as stored, the type
        named (server GfxLightType); light 0 is the unused NONE slot and the sun is the DIR one."""
        out = []
        for _, _, cw, _ in self.v.assets('com_map'):
            n, table = self._u('ComWorld', 'primaryLightCount', cw), self._u('ComWorld', 'primaryLights', cw)
            es = self._size('ComPrimaryLight')
            for i in range(n if table else 0):
                a = table + i * es
                t = self._u('ComPrimaryLight', 'type', a)
                d = self._u('ComPrimaryLight', 'defName', a)
                out.append({
                    'type': LIGHT_TYPES[t] if t < len(LIGHT_TYPES) else f'unknown_{t}',
                    'can_use_shadow_map': self._u('ComPrimaryLight', 'canUseShadowMap', a),
                    'exponent': self._u('ComPrimaryLight', 'exponent', a),
                    'priority': self._u('ComPrimaryLight', 'priority', a),
                    'cull_dist': self._u('ComPrimaryLight', 'cullDist', a),
                    'use_cookie': self._u('ComPrimaryLight', 'useCookie', a),
                    'shadowmap_volume': self._u('ComPrimaryLight', 'shadowmapVolume', a),
                    **{k: self._f(self._at('ComPrimaryLight', f, a), n)
                       for k, f, n in (('color', 'color', 3), ('dir', 'dir', 3), ('origin', 'origin', 3))},
                    **{k: self._f(self._at('ComPrimaryLight', f, a), 1)[0]
                       for k, f in (('radius', 'radius'), ('cos_half_fov_outer', 'cosHalfFovOuter'),
                                    ('cos_half_fov_inner', 'cosHalfFovInner'),
                                    ('cos_half_fov_expanded', 'cosHalfFovExpanded'),
                                    ('rotation_limit', 'rotationLimit'), ('translation_limit', 'translationLimit'),
                                    ('mip_distance', 'mipDistance'), ('d_attenuation', 'dAttenuation'),
                                    ('roundness', 'roundness'))},
                    **{k: self._f(self._at('ComPrimaryLight', f, a), 4)
                       for k, f in (('diffuse_color', 'diffuseColor'), ('falloff', 'falloff'), ('angle', 'angle'),
                                    ('a_ab_b', 'aAbB'), ('cookie_control0', 'cookieControl0'),
                                    ('cookie_control1', 'cookieControl1'), ('cookie_control2', 'cookieControl2'))},
                    'def': self._cstr(d),
                })
        return out

    def light_grid(self):
        """The light grid (GfxWorld.lightGrid): the probes that light models (and other things without lightmaps).

        Grid points are 32 units apart in x and y and 64 in z: point (x, y, z) is at (32x - 131072, 32y - 131072,
        64z - 131072 + offset) (R_LightGridLookup 00A710B0 and R_ShowGridCorner 00A6F5F0; offset is the map's
        "lightgridoffset", clamped to [-64, 64] by R_LoadLightGridHeader). Only some points have an entry; they are
        stored by rows along rowAxis, each row a run-length list of columns along colAxis, each column a run of z
        (R_GetLightGridSampleEntryQuad 00A70B20, enumerated here in storage order). An entry names its SH
        coefficients (coeffs, 9 x RGB), its primary light and the sun's visibility (0-255)."""
        lg = self._at('GfxWorld', 'lightGrid', self.h)
        u = lambda f: self._u('GfxLightGrid', f, lg)  # noqa: E731
        mins = list(struct.unpack('<3H', self.v.rd(self._at('GfxLightGrid', 'mins', lg), 6)))
        maxs = list(struct.unpack('<3H', self.v.rd(self._at('GfxLightGrid', 'maxs', lg), 6)))
        offset = self._f(self._at('GfxLightGrid', 'offset', lg), 1)[0]
        row_axis, col_axis = u('rowAxis'), u('colAxis')
        n_entries, entries_p = u('entryCount'), u('entries')
        raw = self.v.rd(u('rawRowData'), u('rawRowDataSize')) if u('rawRowData') else b''
        starts = struct.unpack(f'<{maxs[row_axis] - mins[row_axis] + 1}H',
                               self.v.rd(u('rowDataStart'), 2 * (maxs[row_axis] - mins[row_axis] + 1)))
        ent = self.v.rd(entries_p, 4 * n_entries) if n_entries else b''
        points = []
        for r, start in enumerate(starts):
            if start == 0xFFFF:
                continue
            o = 4 * start
            col0, ncols, z0, nz, first = struct.unpack_from('<4HI', raw, o)
            wide = nz > 0xFF               # a block's zStart takes two bytes when the row's z range needs them
            o += 12
            col, e = col0, first
            while col < col0 + ncols:
                run, count = raw[o], raw[o + 1]
                if count:
                    zs = struct.unpack_from('<H', raw, o + 2)[0] if wide else raw[o + 2]
                    o += 4 if wide else 3
                    for c in range(run):
                        for k in range(count):
                            pos = [0, 0, 0]
                            pos[row_axis], pos[col_axis], pos[2] = mins[row_axis] + r, col + c, z0 + zs + k
                            ci, light, vis = struct.unpack_from('<HBB', ent, 4 * e)
                            points.append({'pos': pos, 'origin': [32.0 * pos[0] - 131072, 32.0 * pos[1] - 131072,
                                                                  64.0 * pos[2] - 131072 + offset],
                                           'entry': e, 'coeffs': ci, 'primary_light': light, 'visibility': vis})
                            e += 1
                else:
                    o += 2
                col += run
        coeffs = []
        cp = u('coeffs')
        if cp:
            raw_c = self.v.rd(cp, self._size('GfxCompressedLightGridCoeffs') * u('coeffCount'))
            for i in range(u('coeffCount')):
                vals = struct.unpack_from('<27H', raw_c, 54 * i)
                # R_DecodeLightGridCoeffsWeighted 00A6EF30: u16 / 65535 * 32 - 16
                coeffs.append([[vals[3 * k + c] / 65535.0 * 32.0 - 16.0 for c in range(3)] for k in range(9)])
        return {'sun_primary_light': u('sunPrimaryLightIndex'), 'offset': offset, 'row_axis': row_axis,
                'col_axis': col_axis, 'mins': mins, 'maxs': maxs, 'entry_count': n_entries,
                'color_count': u('colorCount'), 'points': points, 'coeffs': coeffs}

    def read(self, vertices=False):
        bounds = self._f(self._at('GfxWorld', 'mins', self.h), 3), self._f(self._at('GfxWorld', 'maxs', self.h), 3)
        return {
            'name': self.name(),
            'base_name': self._cstr(self._u('GfxWorld', 'baseName', self.h)),
            'sky': self._cstr(self._u('GfxWorld', 'skyBoxModel', self.h)),
            'bounds': list(bounds),
            'sun': self.sun(),
            'lightmaps': self.lightmaps(),
            'reflection_probes': self.reflection_probes(),
            'brush_models': self.brush_models(),
            'static_models': self.static_models(),
            'primary_lights': self.primary_lights(),
            'light_grid': self.light_grid(),
            'surfaces': [self.surface(i, vertices) for i in range(self.surface_count())],
        }


def check(w):
    """What the world must satisfy if the rules above are right: [(problem, detail)], and what was measured."""
    problems, stats = [], {'surfaces': 0, 'triangles': 0, 'vertices': 0}
    size0 = w._u('GfxWorldDraw', 'vertexDataSize0', w.draw)
    size1 = w._u('GfxWorldDraw', 'vertexDataSize1', w.draw)
    seen = set()
    for i in range(w.surface_count()):
        s = w.surface(i)
        stats['surfaces'] += 1
        stats['triangles'] += len(s['triangles'])
        o0, o1 = s['vertex_offsets']
        if o0 + STRIDE0 * s['vertex_count'] > size0:
            problems.append(('stream 0 past vd0', i))
        stride1 = STREAM1[s['world_vert_format']][0]
        if stride1 and o1 + stride1 * s['vertex_count'] > size1:
            problems.append(('stream 1 past vd1', i))
        lo, hi = s['bounds']
        # surfaces can share a vertex range (one draw split by material state); a surface's bounds hold the
        # vertices its own triangles use
        for j in sorted({j for tri in s['triangles'] for j in tri}):
            p = s['vertices'][j]['position']
            if any(p[k] < lo[k] - 0.01 or p[k] > hi[k] + 0.01 for k in range(3)):
                problems.append(('vertex outside its surface bounds', (i, j)))
        for j, vx in enumerate(s['vertices']):
            if (o0, j) in seen:
                continue
            seen.add((o0, j))
            stats['vertices'] += 1
            n, t = vx['normal'], vx['tangent']
            ln, lt = math.sqrt(sum(c * c for c in n)), math.sqrt(sum(c * c for c in t))
            if abs(ln - 1) > 0.02:
                problems.append(('normal not unit', (i, j, ln)))
            if lt and abs(sum(a * b for a, b in zip(n, t))) / (ln * lt) > 0.05:
                problems.append(('tangent not perpendicular to normal', (i, j)))
            if vx['binormal_sign'] not in (1.0, -1.0):
                problems.append(('binormal sign not +-1', (i, j, vx['binormal_sign'])))
            if not all(0 <= c <= 1 for c in vx['lightmap_uv']):
                problems.append(('lightmap uv out of range', (i, j)))
        if s['material'] is None:
            problems.append(('surface without material', i))
    for k, m in enumerate(w.static_models()):
        a = m['axis']
        for x in range(3):
            for y in range(3):
                d = sum(a[x][c] * a[y][c] for c in range(3))
                if abs(d - (x == y)) > 0.01:
                    problems.append(('static model axes not orthonormal', k))
                    break
        if m['model'] is None:
            problems.append(('static model without model', k))
    stats['static_models'] = len(w.static_models())
    g = w.light_grid()
    if len(g['points']) != g['entry_count'] or [p['entry'] for p in g['points']] != list(range(g['entry_count'])):
        problems.append(('light grid rows do not give every entry once, in order', (len(g['points']), g['entry_count'])))
    if len({tuple(p['pos']) for p in g['points']}) != len(g['points']):
        problems.append(('two light grid entries at one point', None))
    if any(not (g['mins'][k] <= p['pos'][k] <= g['maxs'][k]) for p in g['points'] for k in range(3)):
        problems.append(('light grid point outside mins/maxs', None))
    if any(p['coeffs'] >= len(g['coeffs']) for p in g['points']):
        problems.append(('light grid entry names coefficients past coeffCount', None))
    if g['color_count']:
        problems.append(('light grid has compressed colours (not seen in the Store zones)', g['color_count']))
    stats['light_grid_points'] = len(g['points'])
    return problems, stats


def write_obj(w, path):
    with open(path, 'w') as f:
        base = 1
        for i in range(w.surface_count()):
            s = w.surface(i)
            f.write(f'g s{i}_{(s["material"] or "none").replace("/", "_")}\n')
            for vx in s['vertices']:
                f.write('v {:.4f} {:.4f} {:.4f}\nvt {:.5f} {:.5f}\nvn {:.4f} {:.4f} {:.4f}\n'.format(
                    *vx['position'], vx['uv'][0], 1 - vx['uv'][1], *vx['normal']))
            for a, b, c in s['triangles']:
                f.write(f'f {a + base}/{a + base}/{a + base} {b + base}/{b + base}/{b + base} '
                        f'{c + base}/{c + base}/{c + base}\n')
            base += len(s['vertices'])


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
    for k, n, h, _ in v.assets('gfx_map'):
        w = World(v, h)
        if '--check' in args:
            problems, stats = check(w)
            import collections
            print(w.name(), stats, dict(collections.Counter(p[0] for p in problems)), problems[:5])
        elif '--obj' in args:
            write_obj(w, args[args.index('--obj') + 1])
        else:
            r = w.read()
            print(json.dumps({k: (r[k] if k != 'surfaces' else r[k][:3]) for k in r}, indent=1)[:4000])


if __name__ == '__main__':
    main()
