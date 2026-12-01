"""Struct layouts for the Store's x64 zone data: the server PDB's types (analysis/CoDMPServer_PC/pdb/types.h) at the
x64 offsets predicted for them (pdb/layout_x64/), with the Store's own corrections (STORE_SIZES).

    from layout import Layouts
    L = Layouts()
    L.struct('WeaponVariantDef')   # -> Struct(name, size, fields=[Field(name, offset, type)])

A type is one of:
    ('int', size, signed) | ('float', size) | ('bool',) | ('enum', name, size)
    ('ptr', type) | ('array', type, count) | ('struct', name) | ('void',)

The prediction lays out the server's x86 types with 8-byte pointers. It is checked, not assumed: the header sizes
of 46 of the 49 asset types the Store loads agree with the Store's own size table (DB_GetXAssetSizeHandler,
1408E7A20); of the three that differ, PhysConstraints and SndBank are explained by STORE_ELEMENT_SIZES and
STORE_OFFSETS, and EmblemSet is restructured (STORE_SIZES).
tests/assets/test_loaders.py checks every pointer the views follow against what the loaders actually loaded.
"""
import re
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PDB = ROOT / 'analysis' / 'CoDMPServer_PC' / 'pdb'

# Header sizes where the Store differs from the prediction (docs/assets.md inventory). EmblemSet is restructured in
# the Store (counts and pointers, 0x70 bytes, loaded by 140209040; the server's holds fixed arrays inline): its view
# stops at the header until its fields are named. PhysConstraints and SndBank are explained below.
STORE_SIZES = {'EmblemSet': 0x70}
NO_FIELDS = {'EmblemSet'}

# Structs whose Store offsets differ from the prediction, field by field, from the loader that reads them:
# struct: (size, {field: offset}); fields not listed keep their predicted offsets.
STORE_OFFSETS = {
    # 1401FA360 loads it as 0x2C bytes, its strings at +0 and +8, entries (count at +0x14) at +0x18 and the data
    # (size at +0x20) at +0x24: packed to 4, unlike the prediction (0x30, natural alignment)
    'SndLoadedAssets': (0x2C, {'zone': 0x0, 'language': 0x8, 'loadedCount': 0x10, 'entryCount': 0x14,
                               'entries': 0x18, 'dataSize': 0x20, 'data': 0x24}),
    # 1401FA450 loads the 0x12E0-byte header with loadedAssets at +0x1294 (4-aligned, as SndLoadedAssets is packed)
    # and the script id lookups (count at +0x12C0) at +0x12C8; the rest follows
    'SndBank': (0x12E0, {'loadedAssets': 0x1294, 'scriptIdLookupCount': 0x12C0, 'scriptIdLookups': 0x12C8,
                         'state': 0x12D0, 'streamRequestId': 0x12D4, 'pendingIo': 0x12D8, 'ioError': 0x12D9,
                         'runtimeAssetLoad': 0x12DA}),
    # PhysConstraint is 8 bytes longer in the Store (STORE_ELEMENT_SIZES), so the header's 16 inline constraints
    # take 0xC90 bytes, the size the Store's table gives
    'PhysConstraints': (0xC90, {}),
}

# Element structs the Store lays out larger than the prediction, with the same fields: the size each Store loader
# loads per element, and why. The pointer fields the loaders follow are at the predicted offsets in each.
STORE_ELEMENT_SIZES = {
    'cbrush_t': (0x70, 'Load_ClipInfo 1401FF270 loads brushes as count * 0x70, aligned to 0x80; the element loader '
                       '140200030 follows sides at +0x20 and verts at +0x60 (predicted: the same, size 0x68). '
                       'The Store aligns it to 16'),
    'GfxSurface': (0x60, '14020D3B0 loads surfaces as count * 0x60 and the material at +0x30 (predicted: the same, '
                         'size 0x58). Aligned to 16'),
    'pathnode_t': (0xB0, '1401FDCB0 loads (nodeCount + 128) * 0xB0 (predicted 0xA8). Aligned to 16'),
    'PhysConstraint': (0xC8, '140200140 loads num_constraints * 200; the element loader 1401FC5E0 reads targetname, '
                             'target_ent1/2, target_bone1/2 and the material at the predicted offsets (predicted '
                             'size 0xC0): 8 more bytes at the end'),
    'DynEntityClient': (0x18, '140200140 loads the client list as count * 0x18 (predicted 0x14)'),
}

SCALARS = {
    'int8_t': ('int', 1, True), 'char': ('int', 1, True), 'signed char': ('int', 1, True),
    'uint8_t': ('int', 1, False), 'unsigned char': ('int', 1, False),
    'int16_t': ('int', 2, True), 'short': ('int', 2, True), 'uint16_t': ('int', 2, False),
    'unsigned short': ('int', 2, False), 'wchar_t': ('int', 2, False),
    'int32_t': ('int', 4, True), 'int': ('int', 4, True), 'long': ('int', 4, True),
    'uint32_t': ('int', 4, False), 'unsigned int': ('int', 4, False), 'unsigned long': ('int', 4, False),
    'int64_t': ('int', 8, True), 'uint64_t': ('int', 8, False), '__int64': ('int', 8, True),
    'float': ('float', 4), 'double': ('float', 8), 'bool': ('bool',), 'void': ('void',),
}

HEAD = re.compile(r'^(struct|union|class) ([^\s{;]+) \{ /\* Size=0x([0-9a-f]+) \*/')
ENUM = re.compile(r'^enum ([^\s:{]+)\s*:\s*([\w ]+?)\s*\{')
MEMBER = re.compile(r'^\s*/\* 0x([0-9a-f]+) \*/ (.+?);(?: /\* BitPos=(\d+) \*/)?$')


@dataclass
class Field:
    name: str
    offset: int        # x64
    type: tuple
    bits: tuple = None  # (position, width) of a bit field


@dataclass
class Struct:
    name: str
    kind: str
    size: int          # x64
    fields: list


class Layouts:
    def __init__(self):
        self.raw, self.enums = {}, {}
        self._parse(PDB / 'types.h')
        self.x64 = {}
        for line in (PDB / 'layout_x64' / 'fields.tsv').read_text().splitlines()[1:]:
            t, f, _, o = line.split('\t')
            self.x64.setdefault(t, {}).setdefault(f, int(o, 16))
        self.sizes, self.aligns = {}, {}
        for line in (PDB / 'layout_x64' / 'types.tsv').read_text().splitlines()[1:]:
            f = line.split('\t')
            if f[7] != 'ok':        # the prediction could not lay it out (x86 mismatch, unknown member type)
                continue
            self.sizes.setdefault(f[0], int(f[3], 16))
            self.aligns.setdefault(f[0], int(f[4]))
        self.sizes.update(STORE_SIZES)
        self.sizes.update({k: v[0] for k, v in STORE_OFFSETS.items()})
        for k, (_, offsets) in STORE_OFFSETS.items():
            self.x64.setdefault(k, {}).update(offsets)
        self.sizes.update({k: v[0] for k, v in STORE_ELEMENT_SIZES.items()})
        self._cache = {}

    def _parse(self, path):
        cur = None
        for line in path.read_text(errors='replace').splitlines():
            m = HEAD.match(line)
            if m:
                cur = self.raw.setdefault(m.group(2), (m.group(1), int(m.group(3), 16), []))
                if cur[2]:          # a second definition of the same name (pdb/type-variants.txt): keep the first
                    cur = None
                continue
            m = ENUM.match(line)
            if m:
                self.enums[m.group(1)] = SCALARS.get(m.group(2).strip(), ('int', 4, True))[1]
                cur = None
                continue
            if line.startswith('};'):
                cur = None
                continue
            if cur is None:
                continue
            m = MEMBER.match(line)
            if m:
                cur[2].append((int(m.group(1), 16), m.group(2), m.group(3)))

    # --- declarations ---
    def decl(self, text):
        """'const char* name[4]' -> (name, type, bitwidth)."""
        bits = None
        m = re.match(r'(.*?)\s*:\s*(\d+)$', text)
        if m:
            text, bits = m.group(1), int(m.group(2))
        dims = [int(d) for d in re.findall(r'\[(\d+)\]', text)]
        text = re.sub(r'\[\d+\]', '', text).strip()
        m = re.match(r'(.*?)([\w]+)$', text)
        base, name = m.group(1).strip(), m.group(2)
        stars = base.count('*')
        base = re.sub(r'\b(const|volatile|struct|union|enum|class)\b', '', base.replace('*', '')).strip()
        base = re.sub(r'\s+', ' ', base)
        t = self.base_type(base)
        for _ in range(stars):
            t = ('ptr', t)
        for d in reversed(dims):
            t = ('array', t, d)
        return name, t, bits

    def base_type(self, name):
        if name in SCALARS:
            return SCALARS[name]
        if name in self.enums:
            return ('enum', name, self.enums[name])
        return ('struct', name)

    # --- layouts ---
    def struct(self, name):
        s = self._cache.get(name)
        if s is None:
            kind, _, members = self.raw[name]
            offs = self.x64.get(name, {})
            fields = []
            for x86, text, bitpos in members:
                fname, t, bits = self.decl(text)
                if fname not in offs:
                    continue
                if any(f.name == fname for f in fields):
                    continue
                fields.append(Field(fname, offs[fname], t, (int(bitpos), bits) if bits else None))
            if name in NO_FIELDS:
                fields = []         # the Store's layout differs; see STORE_SIZES
            s = self._cache[name] = Struct(name, kind, self.sizes[name], fields)
        return s

    def sizeof(self, t):
        k = t[0]
        if k in ('int', 'float'):
            return t[1]
        if k == 'bool':
            return 1
        if k == 'enum':
            return t[2]
        if k == 'ptr':
            return 8
        if k == 'array':
            return self.sizeof(t[1]) * t[2]
        if k == 'struct':
            return self.sizes.get(t[1], 0)
        return 0
