#!/usr/bin/env python3
"""Animations (XAnimParts) as key frames per bone: the reference reader the Forge importer ports
(docs/assets/animations.md has every rule and the code it comes from).

    python3 tools/assets/xanim.py <t6mp_msstore exe> <zone.ff> [--name pb_stand_alert] [--check]

An animation lists its bones (`names`) and gives each one a rotation part and a translation part, in the order of
the part types (`boneCount`, PART_TYPE_* in the server's types). The parts' data is packed into eight shared
streams, read in that order by XAnimCalcParts (server 007B3070 for animations of up to 255 frames, 007B3E90 above)
and XAnimCalcNonLoopEnd (007B1BD0); `read()` walks them the same way and `check()` requires every stream to be used
exactly.

Each part comes out as {type, frames, keys}: `frames` the key frame numbers (0 to numframes, ascending), `keys` one
value per frame number, quaternions (x, y, z, w; not normalised, the game normalises after blending) or
translations (parent-relative, in the bone's parent space). A constant part has one key at frame 0. `sample()` gives
a bone's value at any frame the way XAnimCalcParts does (linear between the two key frames around it, then the
quaternion normalised). Every float is computed as the game computes it in single precision, so the Rust port
(t6zone anim) gives the same numbers bit for bit.
"""
import math
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent / 'loaders'))

QUAT_SCALE = 3.051851e-05   # (float)short * 3.051851e-05 in XAnimCalcParts (1 / 32767)
PART_TYPES = ['no_quat', 'half_quat', 'full_quat', 'half_quat_no_size', 'full_quat_no_size',
              'small_trans', 'trans', 'trans_no_size', 'no_trans']
BIG_TABLE = 0x40            # numframes > 255: a part with this many keys or more keeps its frame numbers in `indices`


class AnimError(Exception):
    pass


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


QS = f32(QUAT_SCALE)


def int_as_float(i):
    return struct.unpack('<f', struct.pack('<i', i))[0]


class Stream:
    """One of XAnimParts' data arrays, consumed from the front as the game's pointers move."""

    def __init__(self, name, values):
        self.name, self.values, self.pos = name, values or [], 0

    def take(self, n):
        if self.pos + n > len(self.values):
            raise AnimError(f'{self.name}: needs {self.pos + n} values, has {len(self.values)}')
        out = self.values[self.pos:self.pos + n]
        self.pos += n
        return out

    def left(self):
        return len(self.values) - self.pos


def quat(raw):
    """int16[2] (z, w; x and y are 0) or int16[4] (x, y, z, w) to the game's floats."""
    q = [f32(r * QS) for r in raw]
    return [0.0, 0.0] + q if len(q) == 2 else q


def dequant(raw, mins, size):
    """XMLoadUByte4 / XMLoadUShort4 give the integer, then mins + value * size (XAnimCalcParts, NonLoopEnd)."""
    return [f32(f32(r * s) + m) for r, m, s in zip(raw, mins, size)]


class Anim:
    def __init__(self, view, header):
        self.v, self.h = view, header
        self.d = view.asset('xanim', header)
        self.z = view.z

    def sstr(self, sid):
        s = self.z.script_strings[sid] if 0 <= sid < len(self.z.script_strings) else None
        return s.decode('latin-1') if s is not None else None

    def _u(self, name):
        t, at = self.v.field('XAnimParts', name, self.h)
        # pointers, and the `indices` union of pointers, are read as the address they hold
        return self.v.u64(at) if t[0] == 'ptr' or t == ('struct', 'XAnimIndices') else self.v.value(t, at, 0)

    def _array(self, name, count, fmt):
        """An XAnimParts array read from memory by its pointer and count field (`fmt` its element)."""
        n, p = self._u(count), self._u(name)
        if not n:
            return []
        if not p:
            raise AnimError(f'{name}: {n} values and no pointer')
        size = struct.calcsize(fmt)
        return list(struct.unpack(f'<{n}{fmt}', self.v.rd(p, n * size)))

    def _names(self, n):
        p = self._u('names')
        return list(struct.unpack(f'<{n}H', self.v.rd(p, 2 * n))) if n else []

    def read(self):
        d = self.d
        n = d['numframes']
        big = n > 255
        S = {k: Stream(k, self._array(k, k + 'Count', f)) for k, f in (
            ('dataByte', 'B'), ('dataShort', 'h'), ('dataInt', 'i'), ('randomDataByte', 'B'),
            ('randomDataShort', 'h'), ('randomDataInt', 'i'))}
        # `indices` (a union of byte and short pointers): the 16-bit frame numbers of the big parts
        S['indices'] = Stream('indices', self._array('indices', 'indexCount', 'H'))
        counts = d['boneCount']
        names = self._names(counts[9])
        if counts[9] != len(names) or sum(counts[:5]) != len(names) or sum(counts[5:9]) != len(names):
            raise AnimError(f'boneCount {counts} does not cover the {len(names)} bones')
        coarse_bad = []

        def frames(table_size):
            """A part's key frame numbers: `table_size + 1` of them (dataShort's first value is table_size)."""
            keys = table_size + 1
            if not big:
                return S['dataByte'].take(keys)
            if table_size < BIG_TABLE:
                return [x & 0xFFFF for x in S['dataShort'].take(keys)]
            # dataShort holds every 256th frame number (and the last), XAnim_GetTimeIndex's first search; the frame
            # numbers themselves are in `indices`
            coarse = [x & 0xFFFF for x in S['dataShort'].take(((table_size - 1) >> 8) + 2)]
            fine = S['indices'].take(keys)
            if coarse != [fine[min(256 * i, table_size)] for i in range(len(coarse))]:
                coarse_bad.append(coarse)
            return fine

        bones = [{'name': self.sstr(s)} for s in names]
        i = 0
        for t in range(5):
            for _ in range(counts[t]):
                kind = PART_TYPES[t]
                if t == 0:
                    part = {'frames': [0], 'keys': [[0.0, 0.0, 0.0, 1.0]]}
                elif t in (1, 2):
                    ts = S['dataShort'].take(1)[0] & 0xFFFF
                    fr = frames(ts)
                    w = 2 if t == 1 else 4
                    raw = S['randomDataShort'].take((ts + 1) * w)
                    part = {'frames': fr, 'keys': [quat(raw[k * w:k * w + w]) for k in range(ts + 1)]}
                else:
                    part = {'frames': [0], 'keys': [quat(S['dataShort'].take(2 if t == 3 else 4))]}
                bones[i]['rot'] = dict(type=kind, **part)
                i += 1
        for t in range(5, 9):
            kind = PART_TYPES[t]
            for _ in range(counts[t]):
                b = S['dataByte'].take(1)[0]
                if b >= len(bones) or 'trans' in bones[b]:
                    raise AnimError(f'{kind} part names bone {b} of {len(bones)}, or it has two')
                if t in (5, 6):
                    ts = S['dataShort'].take(1)[0] & 0xFFFF
                    fr = frames(ts)
                    ints = S['dataInt'].take(6)
                    mins = [int_as_float(x) for x in ints[:3]]
                    size = [int_as_float(x) for x in ints[3:]]
                    src = S['randomDataByte'] if t == 5 else S['randomDataShort']
                    raw = src.take((ts + 1) * 3)
                    if t == 6:
                        raw = [r & 0xFFFF for r in raw]
                    part = {'frames': fr, 'keys': [dequant(raw[3 * k:3 * k + 3], mins, size) for k in range(ts + 1)]}
                elif t == 7:
                    part = {'frames': [0], 'keys': [[int_as_float(x) for x in S['dataInt'].take(3)]]}
                else:
                    part = {'frames': [0], 'keys': [[0.0, 0.0, 0.0]]}
                bones[b]['trans'] = dict(type=kind, **part)
        left = {k: s.left() for k, s in S.items() if s.left()}
        if left:
            raise AnimError(f'data left over: {left}')
        notify = []
        p, es = self._u('notify'), self.v.L.sizeof(('struct', 'XAnimNotifyInfo'))
        for k in range(self._u('notifyCount')):
            a = p + k * es
            f = lambda nm: self.v.value(*self.v.field('XAnimNotifyInfo', nm, a), 0)
            notify.append({'name': f('name'), 'time': f('time')})
        out = {
            'name': d['name'], 'numframes': n, 'framerate': d['framerate'], 'frequency': d['frequency'],
            'loop': d['bLoop'], 'delta': d['bDelta'], 'delta3d': d['bDelta3D'],
            'left_hand_grip_ik': d['bLeftHandGripIK'],
            'notetracks': [{'name': self.sstr(x['name']), 'time': x['time']} for x in notify],
            'bones': bones,
            'root_motion': self.delta(),
        }
        if coarse_bad:
            out['_coarse_bad'] = len(coarse_bad)
        return out

    def delta(self):
        """The root motion (XAnimParts.deltaPart): translation and yaw (quat2) or full rotation (quat), each
        {frames, keys} as the bone parts, or None. XAnim_CalcPosDeltaDuring / XAnim_CalcPosDeltaEntire (007B0D70):
        mins + value * size; the rotations are int16 over 32767 as the bones'."""
        dp = self.d.get('deltaPart')
        if not dp:
            return None
        out = {}
        tr = dp.get('trans')
        if tr:
            if tr['size'] == 0:
                out['trans'] = {'frames': [0], 'keys': [[f32(x) for x in tr['u']['frame0']]]}
            else:
                fr = tr['u']['frames']
                out['trans'] = {'frames': fr['indices'],
                                'keys': [dequant(k, fr['mins'], fr['size']) for k in fr['frames']]}
        for k in ('quat2', 'quat'):
            q = dp.get(k)
            if q:
                if q['size'] == 0:
                    out[k] = {'frames': [0], 'keys': [quat(q['u']['frame0'])]}
                else:
                    fr = q['u']['frames']
                    out[k] = {'frames': fr['indices'], 'keys': [quat(x) for x in fr['frames']]}
        return out or None


def sample(part, frame):
    """A part's value at `frame` (0..numframes, may be fractional): the two keys around it, linearly
    (XAnim_GetTimeIndex finds them, XAnimCalcParts lerps component by component), a quaternion then normalised."""
    fr, keys = part['frames'], part['keys']
    if len(keys) == 1 or frame <= fr[0]:
        v = list(keys[0])
    elif frame >= fr[-1]:
        v = list(keys[-1])
    else:
        k = max(i for i in range(len(fr) - 1) if fr[i] <= frame)
        t = (frame - fr[k]) / (fr[k + 1] - fr[k])
        v = [a + (b - a) * t for a, b in zip(keys[k], keys[k + 1])]
    if len(v) == 4:
        n = math.sqrt(sum(c * c for c in v))
        v = [c / n for c in v] if n else [0.0, 0.0, 0.0, 1.0]
    return v


def check(anim, a):
    """The rules docs/assets/animations.md states, measured on one read animation `a`; [(problem, detail)]."""
    out = []
    n = a['numframes']
    if a.get('_coarse_bad'):
        out.append(('coarse frame table differs from the frame numbers', a['_coarse_bad']))
    parts = [(b['name'], 'rot', b.get('rot')) for b in a['bones']] + [(b['name'], 'trans', b.get('trans'))
                                                                      for b in a['bones']]
    for k, p in (a['root_motion'] or {}).items():
        parts.append(('root motion', k, p))
    for bone, what, p in parts:
        if p is None:
            out.append(('bone without a part', (bone, what)))
            continue
        fr = p['frames']
        if len(fr) != len(p['keys']):
            out.append(('frames and keys differ in count', (bone, what)))
        if len(fr) > 1 and (fr[0] != 0 or fr[-1] != n or any(x >= y for x, y in zip(fr, fr[1:]))):
            out.append(('frame numbers not 0 .. numframes ascending', (bone, what, fr[:3], fr[-3:])))
        for v in p['keys']:
            if not all(math.isfinite(c) for c in v):
                out.append(('non-finite value', (bone, what)))
                break
            if len(v) == 4:
                m = math.sqrt(sum(c * c for c in v))
                if abs(m - 1) > 0.01:
                    out.append(('quaternion not unit', (bone, what, round(m, 4))))
                    break
    return out


def main():
    import load, fastfile
    from view import View
    args = sys.argv[1:]
    want = args[args.index('--name') + 1] if '--name' in args else None
    backing = load.image(args[0])
    with open(args[1], 'rb') as f:
        _, data = fastfile.read_zone(f)
    v = View(load.ZoneLoad(data, backing).run())
    import collections
    import json
    stats = collections.Counter()
    for _, name, h, _ in v.assets('xanim'):
        if want and name != want:
            continue
        x = Anim(v, h)
        a = x.read()
        if '--check' in args:
            stats['animations'] += 1
            for b in a['bones']:
                stats[b['rot']['type']] += 1
                stats[b['trans']['type']] += 1
            for p, detail in check(x, a):
                stats[p] += 1
                print(name, p, detail)
        else:
            print(json.dumps(a))
    if stats:
        print(dict(stats))


if __name__ == '__main__':
    main()
