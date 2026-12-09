#!/usr/bin/env python3
"""Models (XModel) as a neutral mesh: the reference reader the Forge importer ports (docs/assets/models.md has every
rule and the code it comes from).

    python3 tools/assets/xmodel.py <t6mp_msstore exe> <zone.ff> [--name t6_wpn_smg_peacekeeper_view] [--check]

Reads a model loaded by the translated loaders (tools/assets/loaders/load.py) through the Store's layouts
(layout.py), field by field, and gives:

- bones: name, parent (-1 for a root), the local rotation and translation the model stores, and the base pose
  (model space) the model stores in baseMat; `base_pose()` rebuilds the base pose from the local values the way
  XModelCalcBasePose (server 007BBF80) does, which `check()` compares with baseMat.
- lods: the distance and the surfaces each level of detail draws.
- surfaces: material, then per vertex position (model space, in the base pose), normal, tangent, binormal sign,
  UV, color and skin weights [(bone, weight), ...], and the triangles.

--check runs check() on every model and prints what it measured.
"""
import math
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent / 'loaders'))

SKEL_MAT = 0x40          # sizeof(DObjSkelMat): vertsBlend and XRigidVertList.boneOffset are byte offsets into them
WEIGHT_SCALE = 1 / 65536  # sse_weightScale (server 00D2D5F0): 1.52587890625e-05
QUAT_SCALE = 3.051851e-05  # XModelCalcBasePose: (float)q * 3.051851e-05 (1 / 32767)


def unpack_unit_vec(packed):
    """PackedUnitVec: three signed 10-bit fields over 511, as the skinning code decodes normals and tangents
    (R_SkinXSurfaceWeightSse, server 00AAA170: AND sse_DecN4Mask {3FF, FFC00, 3FF00000}, XOR g_XMXorDec4 {200,
    80000, 20000000}, convert, ADD sse_DecN4Add {-512, -524288, -536870912}, MUL sse_DecN4Mul {1/511, ...})."""
    out = []
    for i in range(3):
        field = (packed >> (10 * i)) & 0x3FF
        out.append(((field ^ 0x200) - 512) / 511)
    return out


def half(h):
    return struct.unpack('<e', struct.pack('<H', h))[0]


class Model:
    def __init__(self, view, header):
        self.v, self.h = view, header
        self.z = view.z
        f = lambda name: view.field('XModel', name, header)
        self.name = view.cstr(view.u64(f('name')[1]))
        self.num_bones = view.value(*f('numBones'), 0)
        self.num_root = view.value(*f('numRootBones'), 0)
        self.num_surfs = view.value(*f('numsurfs'), 0)
        self.num_lods = view.value(*f('numLods'), 0)

    def _f(self, struct_name, name, a):
        return self.v.field(struct_name, name, a)

    def _u(self, struct_name, name, a):
        t, at = self._f(struct_name, name, a)
        return self.v.value(t, at, 0) if t[0] != 'ptr' else self.v.u64(at)

    def _rd(self, a, n):
        return self.v.rd(a, n)

    # --- bones ---
    def bones(self):
        n, roots = self.num_bones, self.num_root
        names = self._rd(self._u('XModel', 'localBoneNames', self.h), 2 * n) if n else b''
        parents = self._rd(self._u('XModel', 'localParentList', self.h), n - roots) if n > roots else b''
        quats = self._rd(self._u('XModel', 'localQuats', self.h), 8 * (n - roots)) if n > roots else b''
        trans = self._rd(self._u('XModel', 'localTrans', self.h), 12 * (n - roots)) if n > roots else b''
        base = self._u('XModel', 'baseMat', self.h)
        out = []
        for i in range(n):
            sid = struct.unpack_from('<H', names, 2 * i)[0]
            name = self.z.script_strings[sid] if sid < len(self.z.script_strings) else None
            bone = {'name': name.decode('latin-1') if name else None}
            if i < roots:
                bone.update(parent=-1, quat=[0.0, 0.0, 0.0, 1.0], trans=[0.0, 0.0, 0.0])
            else:
                k = i - roots
                # the parent is `parentList[k]` bones before (XModelCalcBasePose: pfVar1 + *parentList * -8)
                bone['parent'] = i - parents[k]
                bone['quat'] = [q * QUAT_SCALE for q in struct.unpack_from('<4h', quats, 8 * k)]
                bone['trans'] = list(struct.unpack_from('<3f', trans, 12 * k))
            if base:
                q = struct.unpack('<8f', self._rd(base + 32 * i, 32))
                bone['base_quat'], bone['base_trans'] = list(q[:4]), list(q[4:7])
            out.append(bone)
        return out

    @staticmethod
    def base_pose(bones):
        """The base pose from the local values, as XModelCalcBasePose (server 007BBF80) computes it: roots
        {quat (0,0,0,1), trans 0, transWeight 2}; each other bone's quat the parent's times its own (the formula
        below is the function's), transWeight 2 / |quat|^2 (or quat w = 1, weight 2 when |quat|^2 <= 0.001), and its
        trans the local one transformed by the parent (MatrixTransformVectorQuatTrans 00480D30)."""
        mats = []
        for b in bones:
            if b['parent'] < 0:
                mats.append(([0.0, 0.0, 0.0, 1.0], [0.0, 0.0, 0.0], 2.0))
                continue
            (px, py, pz, pw), pt, pwt = mats[b['parent']]
            x, y, z, w = b['quat']
            q = [pw * x + px * w + py * z - y * pz,
                 pw * y - px * z + py * w + x * pz,
                 pw * z + px * y - py * x + w * pz,
                 pw * w - px * x - py * y - z * pz]
            d = sum(c * c for c in q)
            if d <= 0.001:
                q[3], wt = 1.0, 2.0
            else:
                wt = 2.0 / d
            mats.append((q, transform(b['trans'], (px, py, pz, pw), pt, pwt), wt))
        return mats

    # --- surfaces ---
    def surface_address(self, i):
        return self._u('XModel', 'surfs', self.h) + i * self.v.L.sizeof(('struct', 'XSurface'))

    def materials(self):
        p = self._u('XModel', 'materialHandles', self.h)
        out = []
        for i in range(self.num_surfs):
            m = self.v.u64(p + 8 * i) if p else 0
            out.append(self.v.asset_name('material', m) if m in self.v.headers else
                       (self.v.placeholders.get(m, (None, None))[1]))
        return out

    def lods(self):
        f = next(f for f in self.v.L.struct('XModel').fields if f.name == 'lodInfo')
        es = self.v.L.sizeof(('struct', 'XModelLodInfo'))
        out = []
        for i in range(self.num_lods):
            a = self.h + f.offset + i * es
            first, count = self._u('XModelLodInfo', 'surfIndex', a), self._u('XModelLodInfo', 'numsurfs', a)
            out.append({'dist': self._u('XModelLodInfo', 'dist', a), 'surfaces': list(range(first, first + count))})
        return out

    def surface(self, i, material=None):
        s = self.surface_address(i)
        S = 'XSurface'
        vcount, tcount = self._u(S, 'vertCount', s), self._u(S, 'triCount', s)
        verts = self._u(S, 'verts0', s)
        out = {'material': material, 'vertex_count': vcount, 'positions': [], 'normals': [], 'tangents': [],
               'binormal_sign': [], 'uvs': [], 'colors': []}
        raw = self._rd(verts, 32 * vcount) if verts else b''
        V = {f.name: f.offset for f in self.v.L.struct('GfxPackedVertex').fields}
        for k in range(vcount if verts else 0):
            o = 32 * k
            out['positions'].append(list(struct.unpack_from('<3f', raw, o + V['xyz'])))
            out['binormal_sign'].append(struct.unpack_from('<f', raw, o + V['binormalSign'])[0])
            out['colors'].append(list(raw[o + V['color']:o + V['color'] + 4]))
            u, w = struct.unpack_from('<2H', raw, o + V['texCoord'])
            out['uvs'].append([half(u), half(w)])
            out['normals'].append(unpack_unit_vec(struct.unpack_from('<I', raw, o + V['normal'])[0]))
            out['tangents'].append(unpack_unit_vec(struct.unpack_from('<I', raw, o + V['tangent'])[0]))
        tris = self._u(S, 'triIndices', s)
        idx = struct.unpack(f'<{3 * tcount}H', self._rd(tris, 6 * tcount)) if tris else ()
        out['triangles'] = [list(idx[j:j + 3]) for j in range(0, len(idx), 3)]
        out['weights'] = self.weights(s, vcount)
        return out

    def weights(self, s, vcount):
        """Per vertex [(bone, weight), ...]. A surface with rigid vertex lists binds each list's vertices, in order,
        to one bone (R_SkinXSurfaceRigid, server 00AA9650: the list's boneOffset added to the bone matrices);
        otherwise vertInfo.vertsBlend holds, in order, vertCount[0] vertices of one bone [b0], vertCount[1] of two
        [b0, b1, w1], vertCount[2] of three [b0, b1, w1, b2, w2] and vertCount[3] of four [..., b3, w3]
        (Load_XSurfaceVertexInfo 0053B2A0 sizes it so; R_SkinXSurfaceWeight 00AAB460 and its Sse variants read it so:
        bones are byte offsets into the 64-byte DObjSkelMats, weights times 1/65536, b0 gets 1 minus the rest)."""
        S = 'XSurface'
        lists = self._u(S, 'vertListCount', s)
        if lists:
            vl = self._u(S, 'vertList', s)
            es = self.v.L.sizeof(('struct', 'XRigidVertList'))
            out = []
            for j in range(lists):
                a = vl + j * es
                bone = self._u('XRigidVertList', 'boneOffset', a) // SKEL_MAT
                out += [[(bone, 1.0)]] * self._u('XRigidVertList', 'vertCount', a)
            return out
        vi = self._f(S, 'vertInfo', s)[1]
        counts = self.v.value(*self._f('XSurfaceVertexInfo', 'vertCount', vi), 0)
        blend = self._u('XSurfaceVertexInfo', 'vertsBlend', vi)
        total = counts[0] + 3 * counts[1] + 5 * counts[2] + 7 * counts[3]
        data = struct.unpack(f'<{total}H', self._rd(blend, 2 * total)) if blend and total else ()
        out, p = [], 0
        for extra, n in enumerate(counts):
            for _ in range(n):
                rec = data[p:p + 1 + 2 * extra]
                p += 1 + 2 * extra
                ws = [(rec[1 + 2 * j] // SKEL_MAT, rec[2 + 2 * j] * WEIGHT_SCALE) for j in range(extra)]
                out.append([(rec[0] // SKEL_MAT, 1.0 - sum(w for _, w in ws))] + ws)
        return out

    def read(self):
        mats = self.materials()
        return {'name': self.name, 'bones': self.bones(), 'lods': self.lods(),
                'surfaces': [self.surface(i, mats[i]) for i in range(self.num_surfs)]}


def transform(v, q, t, wt):
    """MatrixTransformVectorQuatTrans (server 00480D30): v rotated by the quaternion q scaled by its transWeight,
    plus t; the function's own formula."""
    x, y, z, w = q
    xw, yw = x * wt, y * wt
    xx, zwz, zz = x * xw, w * z * wt, z * z * wt
    return [v[0] * (1 - (zz + y * yw)) + v[1] * (y * xw - zwz) + v[2] * (w * yw + z * xw) + t[0],
            v[0] * (zwz + y * xw) + v[1] * (1 - (zz + xx)) + v[2] * (z * yw - w * xw) + t[1],
            v[0] * (z * xw - w * yw) + v[1] * (z * yw + w * xw) + v[2] * (1 - (y * yw + xx)) + t[2]]


def check(m):
    """What a model must satisfy if the rules above are right: [(problem, detail)]."""
    problems = []
    bones = m.bones()
    for i, b in enumerate(bones):
        if b['parent'] >= i:
            problems.append(('parent not before bone', i))
    if bones and 'base_quat' in bones[0]:
        for i, (b, (q, t, _)) in enumerate(zip(bones, Model.base_pose(bones))):
            dq = max(abs(a - c) for a, c in zip(q, b['base_quat']))
            dt = max(abs(a - c) for a, c in zip(t, b['base_trans']))
            if dq > 1e-4 or dt > 1e-3 * max(1.0, max(abs(c) for c in t)):
                problems.append(('base pose differs from baseMat', (i, dq, dt)))
                break
    for i in range(m.num_surfs):
        s = m.surface(i)
        n = s['vertex_count']
        if len(s['weights']) != n:
            problems.append(('weights for a different vertex count', (i, len(s['weights']), n)))
        for ws in s['weights']:
            if any(not 0 <= bone < max(m.num_bones, 1) for bone, _ in ws) or ws[0][1] < -1e-6:
                problems.append(('bad weight', (i, ws)))
                break
        if any(c >= n for t in s['triangles'] for c in t):
            problems.append(('index past the vertices', i))
        for nv in s['normals']:
            if abs(math.sqrt(sum(c * c for c in nv)) - 1) > 0.02:
                problems.append(('normal not unit', (i, nv)))
                break
    return problems


def main():
    import argparse
    import fastfile
    import load
    from view import View
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('exe')
    ap.add_argument('zone')
    ap.add_argument('--name')
    ap.add_argument('--check', action='store_true')
    a = ap.parse_args()
    with open(a.zone, 'rb') as f:
        _, data = fastfile.read_zone(f)
    v = View(load.ZoneLoad(data, load.image(a.exe)).run())
    import json
    bad = 0
    for kind, name, h, _ in v.assets('xmodel', a.name):
        m = Model(v, h)
        if a.check:
            p = check(m)
            bad += bool(p)
            if p:
                print(name, p[:3])
        else:
            print(json.dumps(m.read()))
    if a.check:
        print(f'{bad} model(s) with problems')


if __name__ == '__main__':
    main()
