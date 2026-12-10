#!/usr/bin/env python3
"""Named views of loaded Store assets: the memory the translated loaders filled (tools/assets/loaders/load.py), read
through the server PDB's types at their x64 offsets (layout.py).

    python3 tools/assets/view.py <t6mp_msstore exe> <zone.ff> [--type weapon] [--name ar_standard_mp] [--depth N]

prints JSON, one object per asset. Pointers are followed as the loaders laid the data out:

- how many elements a pointer points at comes from what the loaders loaded for that very field (ZoneLoad.
  field_sizes: the size of the Load_Stream that followed the store of the field's new value), over the element
  size; for a pointer the loaders did not load (an alias into earlier data), from the allocation holding it. The
  layouts are checked against it: a size that is not a whole number of elements means the predicted layout is
  wrong, and is reported (View.mismatches).
- a pointer to another asset's header becomes {"asset": type, "name": name}; an asset the zone only names
  (DB_FindXAssetHeader's placeholder) gets "missing": true.
- data reached a second time becomes {"ref": "<hex address>"}; `void *` data becomes {"blob": address, "size": n}
  (View.blob gives the bytes).
"""
import bisect
import json
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent / 'loaders'))
from layout import Layouts  # noqa: E402
from zone import ASSET_TYPES  # noqa: E402

# The struct each asset type's header points at (the server's XAssetHeader members, db_registry.cpp's order)
HEADER_STRUCTS = {
    'xmodelpieces': 'XModelPieces', 'physpreset': 'PhysPreset', 'physconstraints': 'PhysConstraints',
    'destructibledef': 'DestructibleDef', 'xanim': 'XAnimParts', 'xmodel': 'XModel', 'material': 'Material',
    'techset': 'MaterialTechniqueSet', 'image': 'GfxImage', 'sound': 'SndBank', 'sound_patch': 'SndPatch',
    'col_map_sp': 'clipMap_t', 'col_map_mp': 'clipMap_t', 'com_map': 'ComWorld', 'game_map_sp': 'GameWorldSp',
    'game_map_mp': 'GameWorldMp', 'map_ents': 'MapEnts', 'gfx_map': 'GfxWorld', 'lightdef': 'GfxLightDef',
    'font': 'Font_s', 'fonticon': 'FontIcon', 'menufile': 'MenuList', 'menu': 'menuDef_t',
    'localize': 'LocalizeEntry', 'weapon': 'WeaponVariantDef', 'attachment': 'WeaponAttachment',
    'attachmentunique': 'WeaponAttachmentUnique', 'weaponcamo': 'WeaponCamo', 'snddriverglobals': 'SndDriverGlobals',
    'fx': 'FxEffectDef', 'impactfx': 'FxImpactTable', 'rawfile': 'RawFile', 'stringtable': 'StringTable',
    'leaderboarddef': 'LeaderboardDef', 'xGlobals': 'XGlobals', 'ddl': 'ddlRoot_t', 'glasses': 'Glasses',
    'emblemset': 'EmblemSet', 'scriptparsetree': 'ScriptParseTree', 'keyvaluepairs': 'KeyValuePairs',
    'vehicle': 'VehicleDef', 'memoryblock': 'MemoryBlock', 'addon_map_ents': 'AddonMapEnts',
    'tracer': 'TracerDef', 'skinnedverts': 'SkinnedVertsDef', 'qdb': 'Qdb', 'slug': 'Slug',
    'footsteptable': 'FootstepTableDef', 'footstepfxtable': 'FootstepFXTableDef', 'zbarrier': 'ZBarrierDef',
}


def type_name(t):
    k = t[0]
    if k == 'int':
        return f"{'' if t[2] else 'u'}int{8 * t[1]}"
    if k == 'float':
        return 'float' if t[1] == 4 else 'double'
    if k == 'ptr':
        return type_name(t[1]) + '*'
    if k == 'array':
        return f'{type_name(t[1])}[{t[2]}]'
    if k in ('struct', 'enum'):
        return t[1]
    return k


class View:
    def __init__(self, zone, layouts=None):
        self.z, self.L = zone, layouts or Layouts()
        self.mem = zone.mem
        self.starts = sorted(zone.allocations)
        self.headers = {}             # every header the loaders linked, nested ones included (their pool copies)
        for t, h in zone.linked:
            self.headers.setdefault(h, ASSET_TYPES[t])
        self.placeholders = {h: (ASSET_TYPES[t], name.decode('latin-1')) for (t, name), h in
                             zip(zone.missing, zone.missing_headers)}
        self.mismatches = {}      # (struct, field) -> [allocation size, element size]
        self.inline_limit = 1 << 16   # arrays larger than this many bytes are described, not read
        self.seen = set()
        self.numframes = 0            # the XAnimParts being viewed: its delta parts' index width depends on it

    # --- memory ---
    def rd(self, a, n):
        return self.mem.read(a, n)

    def u64(self, a):
        return struct.unpack('<Q', self.rd(a, 8))[0]

    def cstr(self, a):
        return self.z._cstr(a).decode('latin-1')

    def blob(self, a, n):
        return self.rd(a, n)

    def allocation(self, p):
        i = bisect.bisect_right(self.starts, p) - 1
        if i < 0:
            return None
        s = self.starts[i]
        size, _ = self.z.allocations[s]
        return (s, size) if p < s + size else None

    # --- assets ---
    def assets(self, kind=None, name=None):
        for t, h in self.z.assets:
            k = ASSET_TYPES[t]
            if kind and k != kind:
                continue
            st = HEADER_STRUCTS.get(k)
            n = self.asset_name(k, h)
            if name and n != name:
                continue
            yield k, n, h, st

    def asset_name(self, kind, h):
        """The first string of the header, looking into a leading struct (Material keeps it in info.name)."""
        if not h or kind not in HEADER_STRUCTS:
            return None
        name, a = HEADER_STRUCTS[kind], h
        for _ in range(4):
            s = self.L.struct(name)
            if not s.fields:
                return None
            f = next((f for f in s.fields if f.type == ('ptr', ('int', 1, True))), None)
            if f is not None:
                p = self.u64(a + f.offset)
                return self.cstr(p) if p else None
            first = s.fields[0]
            if first.type[0] != 'struct' or first.offset != 0:
                return None
            name = first.type[1]
        return None

    def asset(self, kind, h, depth=64):
        self.seen = {(h, ('struct', HEADER_STRUCTS[kind]))}
        if kind == 'xanim':
            self.numframes = self.value(*self.field('XAnimParts', 'numframes', h), 0)
        return self.value(('struct', HEADER_STRUCTS[kind]), h, depth, root=True)

    def images_by_name(self):
        """name -> [header] of every image the load linked, the inline ones materials load included (the asset
        list holds only the zone's top-level images)."""
        if not hasattr(self, '_images'):
            self._images = {}
            for t, h in self.z.linked:
                if ASSET_TYPES[t] == 'image' and h:
                    n = self.asset_name('image', h)
                    if n is not None and h not in self._images.get(n, []):
                        self._images.setdefault(n, []).append(h)
        return self._images

    def load_def(self, image):
        """The GfxImageLoadDef the image at `image` was loaded with, as the texture creator saw it (load.py keeps a
        copy: the creator clears GfxImage.texture and the temp block is reused), or None: {level_count, flags,
        format, resource_size, data}. resource_size 0 means the pixels are not in the zone."""
        b = self.z.load_defs.get(self.field('GfxImage', 'texture', image)[1])
        if b is None:
            return None
        level_count, flags, fmt, size = struct.unpack_from('<BB2xiI', b, 0)
        return {'level_count': level_count, 'flags': flags, 'format': fmt, 'resource_size': size, 'data': b[12:]}

    def field(self, struct, name, a):
        """(type, address) of a named field of the struct at a."""
        f = next(f for f in self.L.struct(struct).fields if f.name == name)
        return f.type, a + f.offset

    def array(self, t, p, n, depth):
        """n elements of type t at p, read, or described when large (as pointer() does)."""
        if depth <= 0 or n * self.L.sizeof(t) > self.inline_limit:
            return {'at': f'{p:X}', 'count': n, 'type': type_name(t)}
        es = self.L.sizeof(t)
        return [self.value(t, p + i * es, depth - 1) for i in range(n)]

    # --- values ---
    def elements(self, t, p, n, depth=64):
        """The n elements of type t at p (for an array the views describe instead of reading)."""
        es = self.L.sizeof(t)
        for i in range(n):
            yield self.value(t, p + i * es, depth)

    def value(self, t, a, depth, root=False, owner=None):
        k = t[0]
        if k == 'int':
            return int.from_bytes(self.rd(a, t[1]), 'little', signed=t[2])
        if k == 'enum':
            return int.from_bytes(self.rd(a, t[2]), 'little', signed=True)
        if k == 'bool':
            return self.rd(a, 1)[0] != 0
        if k == 'float':
            return struct.unpack('<f' if t[1] == 4 else '<d', self.rd(a, t[1]))[0]
        if k == 'array':
            es = self.L.sizeof(t[1])
            if t[1] == ('int', 1, True):           # char[n]: a string
                raw = self.rd(a, t[2])
                return raw.split(b'\0', 1)[0].decode('latin-1')
            return [self.value(t[1], a + i * es, depth, owner=owner) for i in range(t[2])]
        if k == 'struct':
            return self.struct(t[1], a, depth)
        if k == 'ptr':
            return self.pointer(t[1], self.u64(a), depth, owner, a)
        return None

    def struct(self, name, a, depth):
        special = SPECIAL.get(name)
        if special is not None:
            return special(self, a, depth)
        if name not in self.L.raw:
            return {'bytes': self.rd(a, self.L.sizeof(('struct', name))).hex()}
        return self.plain_struct(name, a, depth)

    def plain_struct(self, name, a, depth, skip=()):
        s = self.L.struct(name)
        if not s.fields:
            return {'bytes': self.rd(a, s.size).hex(), 'layout': 'unknown'}
        if s.kind == 'union':
            whole = [f for f in s.fields if f.offset == 0 and self.L.sizeof(f.type) == s.size]
            f = (whole or s.fields)[0]
            return self.value(f.type, a + f.offset, depth, owner=(name, f.name))
        out, done = {}, set()
        for f in s.fields:
            if f.name in skip:
                continue
            if f.bits:
                word = int.from_bytes(self.rd(a + f.offset, 4), 'little')
                out[f.name] = (word >> f.bits[0]) & ((1 << f.bits[1]) - 1)
                continue
            if f.offset in done and f.type[0] == 'ptr':
                continue                            # an anonymous union's other name for the same pointer
            done.add(f.offset)
            out[f.name] = self.value(f.type, a + f.offset, depth, owner=(name, f.name))
        return out

    def pointer(self, t, p, depth, owner, at=None):
        if p == 0:
            return None
        if t == ('int', 1, True):
            return self.cstr(p)
        if p in self.headers:
            kind = self.headers[p]
            return {'asset': kind, 'name': self.asset_name(kind, p)}
        if p in self.placeholders:
            kind, name = self.placeholders[p]
            return {'asset': kind, 'name': name, 'missing': True}
        special = SPECIAL_POINTERS.get(t[1]) if t[0] == 'struct' else None
        if special is not None:
            if (p, t) in self.seen:
                return {'ref': f'{p:X}'}
            self.seen.add((p, t))
            return special(self, p, depth - 1)
        # how much the loaders loaded for this field; else the allocation that starts or holds p
        size = self.z.field_sizes.get(at)
        if size is None:
            al = self.allocation(p)
            if al is None:
                return {'unresolved': f'{p:X}'}
            size = al[0] + al[1] - p
            exact = False          # an alias: the count is a guess, so it checks nothing
        else:
            exact = True
        if size == 0:
            return []               # an empty array: its pointer is just where the stream was
        es = self.L.sizeof(t)
        # data reached a second time is a reference; keyed by type too, since a struct and its first field share
        # an address
        key = (p, t)
        if key in self.seen:
            return {'ref': f'{p:X}'}
        self.seen.add(key)
        if t[0] == 'void' or t == ('int', 1, False) and size > 4096:
            return {'blob': f'{p:X}', 'size': size}
        if es == 0:
            return {'blob': f'{p:X}', 'size': size, 'type': str(t)}
        n = size // es
        if exact and size % es and owner:
            self.mismatches.setdefault(owner, [size, es])
        if depth <= 0 or n * es > self.inline_limit:
            # large arrays (vertices, indices, lightmaps) stay in memory: View.elements(t, p, n) reads them
            return {'at': f'{p:X}', 'count': n, 'type': type_name(t)}
        if n == 1:
            return self.value(t, p, depth - 1, owner=owner)
        return [self.value(t, p + i * es, depth - 1, owner=owner) for i in range(n)]


# Structs with a union whose member another field chooses, read the way their Store loaders choose it.
def fx_visual(v, elem_type, a, depth, owner):
    """One FxElemVisuals by the element type, as 1401FE530 loads it: 7 a model, 9 a light, 10 a sound name, 12 an
    effect (by name, then DB_FindXAssetHeader), 8 nothing, anything else a material."""
    p = v.u64(a)
    kind = {7: ('struct', 'XModel'), 9: ('struct', 'GfxLightDef'), 10: ('int', 1, True),
            12: ('struct', 'FxEffectDef')}.get(elem_type, ('struct', 'Material'))
    if elem_type == 8:
        return None
    return v.pointer(kind, p, depth, owner, a)


def fx_elem_def(v, a, depth):
    """FxElemDef: its visuals union by elemType and visualCount, as 1401FE610 loads it. Type 11 (marks) is an
    array of visualCount FxElemMarkVisuals; otherwise one visual in place when visualCount < 2, else an array of
    visualCount visuals."""
    out = v.plain_struct('FxElemDef', a, depth, skip={'visuals'})
    f = next(f for f in v.L.struct('FxElemDef').fields if f.name == 'visuals')
    at, n, t = a + f.offset, out['visualCount'], out['elemType']
    owner = ('FxElemDef', 'visuals')
    if t == 11:
        out['visuals'] = v.pointer(('struct', 'FxElemMarkVisuals'), v.u64(at), depth, owner, at)
    elif n < 2:
        out['visuals'] = fx_visual(v, t, at, depth, owner)
    else:
        p = v.u64(at)
        out['visuals'] = None if not p else [fx_visual(v, t, p + 8 * i, depth, owner) for i in range(n)]
    return out


def pathnode_tree(v, a, depth):
    """pathnode_tree_t: a leaf (axis < 0) holds node indexes, a split holds two children, as 1401FDB00 loads it."""
    out = v.plain_struct('pathnode_tree_t', a, depth, skip={'u'})
    f = next(f for f in v.L.struct('pathnode_tree_t').fields if f.name == 'u')
    if out['axis'] < 0:
        out['u'] = v.struct('pathnode_tree_nodes_t', a + f.offset, depth)
    else:
        out['u'] = [v.pointer(('struct', 'pathnode_tree_t'), v.u64(a + f.offset + 8 * i), depth - 1,
                              ('pathnode_tree_t', 'child'), a + f.offset + 8 * i) for i in range(2)]
    return out


SPECIAL = {'FxElemDef': fx_elem_def, 'pathnode_tree_t': pathnode_tree}


# Variable-length animation parts. Each is loaded as its header, then the union `u` in place after it, chosen by the
# header's size, then (for frames) the indices in place after the frames struct: one per frame, size + 1 of them,
# uint16 when the animation has more than 255 frames, else bytes. Their headers are read by an inlined Load_Stream,
# which no stand-in sees, so the views cannot size these pointers from the loads; they read them as the loaders do.
def anim_indices(v, a, n, depth):
    t = ('int', 2, False) if v.numframes > 0xFF else ('int', 1, False)
    return v.array(t, a, n, depth)


def anim_part_trans(v, p, depth):
    """XAnimPartTrans, as Load_XAnimPartTrans 1401F9770 loads it (server 0053A380): `size` 0 holds one frame0
    (vec3); otherwise XAnimPartTransFrames (1401F9670, server 0053A2D0): mins and size, the indices in place, and
    the frames (Load_XAnimDynamicFrames, server 0053A200): size + 1 frames of three bytes when smallTrans, else of
    three uint16."""
    st, (tt, ut) = 'XAnimPartTrans', v.field('XAnimPartTrans', 'u', p)
    size = v.value(*v.field(st, 'size', p), depth)
    small = v.value(*v.field(st, 'smallTrans', p), depth)
    out = {'size': size, 'smallTrans': small}
    if size == 0:
        out['u'] = {'frame0': v.value(('struct', 'vec3_t'), ut, depth)}
        return out
    fs = 'XAnimPartTransFrames'
    frames = {'mins': v.value(*v.field(fs, 'mins', ut), depth), 'size': v.value(*v.field(fs, 'size', ut), depth)}
    ft, fa = v.field(fs, 'frames', ut)
    fp = v.u64(fa)
    elem = ('array', ('int', 1, False) if small else ('int', 2, False), 3)
    frames['frames'] = v.array(elem, fp, size + 1, depth) if fp else None
    frames['indices'] = anim_indices(v, v.field(fs, 'indices', ut)[1], size + 1, depth)
    out['u'] = {'frames': frames}
    return out


def anim_delta_quat(header, frames_struct, width):
    """XAnimDeltaPartQuat (Load_XAnimDeltaPartQuat 1401F9440, server 0053A010) and XAnimDeltaPartQuat2 (server
    00539D40): `size` 0 holds one frame0 of `width` int16; otherwise the frames struct (server 00539F30 and
    00539C60): the indices in place, then size + 1 frames of `width` int16."""
    def read(v, p, depth):
        size = v.value(*v.field(header, 'size', p), depth)
        ut = v.field(header, 'u', p)[1]
        if size == 0:
            return {'size': 0, 'u': {'frame0': v.value(('array', ('int', 2, True), width), ut, depth)}}
        fp = v.u64(v.field(frames_struct, 'frames', ut)[1])
        return {'size': size, 'u': {'frames': {
            'frames': v.array(('array', ('int', 2, True), width), fp, size + 1, depth) if fp else None,
            'indices': anim_indices(v, v.field(frames_struct, 'indices', ut)[1], size + 1, depth)}}}
    return read


SPECIAL_POINTERS = {
    'XAnimPartTrans': anim_part_trans,
    'XAnimDeltaPartQuat': anim_delta_quat('XAnimDeltaPartQuat', 'XAnimDeltaPartQuatDataFrames', 4),
    'XAnimDeltaPartQuat2': anim_delta_quat('XAnimDeltaPartQuat2', 'XAnimDeltaPartQuatDataFrames2', 2),
}


def main():
    import argparse
    import fastfile
    import load
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('exe')
    ap.add_argument('zone')
    ap.add_argument('--type')
    ap.add_argument('--name')
    ap.add_argument('--depth', type=int, default=64)
    a = ap.parse_args()
    with open(a.zone, 'rb') as f:
        _, data = fastfile.read_zone(f)
    z = load.ZoneLoad(data, load.image(a.exe)).run()
    v = View(z)
    for kind, name, h, st in v.assets(a.type, a.name):
        if st is None:
            continue
        print(json.dumps({'type': kind, 'name': name, 'data': v.asset(kind, h, a.depth)}, default=str))
    for (s, f), (size, es) in sorted(v.mismatches.items()):
        print(f'layout mismatch: {s}.{f}: allocation of {size} bytes, element {es}', file=sys.stderr)


if __name__ == '__main__':
    main()
