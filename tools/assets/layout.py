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
1408E7A20); the three that differ are in STORE_SIZES and have no field layout here until their loaders are read.
tests/assets/test_layouts.py checks every pointer the views follow against what the loaders actually allocated.
"""
import re
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PDB = ROOT / 'analysis' / 'CoDMPServer_PC' / 'pdb'

# Header sizes where the Store differs from the prediction (docs/assets.md inventory): its structs gained or lost
# fields. Views of these types stop at the header until their layouts are taken from the Store loaders.
STORE_SIZES = {'PhysConstraints': 0xC90, 'SndBank': 0x12E0, 'EmblemSet': 0x70}

# Fields whose loaded data is not a whole number of the predicted element (tools/assets/view.py, measured by
# tests/assets/test_loaders.py): the Store's element type differs from the server's x64 prediction, so views of these
# arrays are wrong past the first element until the Store layout is read from its loader. (struct, field): the
# allocation measured on mp_hijacked / code_post_gfx_mp / common_mp, and the predicted element size.
STORE_DIFFERS = {
    ('ClipInfo', 'brushes'): 'cbrush_t: 757,568 bytes, predicted 104 (a whole number of 112)',
    ('clipMap_t', 'box_brush'): 'cbrush_t: 112 bytes, predicted 104',
    ('clipMap_t', 'constraints'): 'PhysConstraint: 7,000 bytes, predicted 192 (a whole number of 200)',
    ('clipMap_t', 'dynEntClientList'): 'DynEntityClient: 13,416 bytes, predicted 20 (a whole number of 24)',
    ('GfxWorldDpvsStatic', 'surfaces'): 'GfxSurface: 227,136 bytes, predicted 88 (a whole number of 96)',
    ('PathData', 'nodes'): 'pathnode_t: 97,504 bytes, predicted 168 (a whole number of 176)',
    # unions whose loaded member depends on another field; the view reads the first member
    ('FxElemDefVisuals', 'markArray'): 'union chosen by FxElemDef.elemType (markArray, array or instance): 23 and 24 '
                                       'bytes loaded for elements that are not marks',
    ('pathnode_tree_info_t', 'child'): 'union of child pointers and a node list, chosen by the tree axis: 4 bytes',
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
            if name in STORE_SIZES:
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
