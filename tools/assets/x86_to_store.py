#!/usr/bin/env python3
"""Convert an x86 zone (Steam's, or a community PC map) to the Store's x64 zone and fastfile.

    x86_to_store.py <t6mp_msstore exe> ZONE.ff OUT.ff

Both games read a zone with the same loaders compiled for different pointer sizes, so both read the same data in the
same order. The Store's loaders, translated (loaders/load.py), run here on the x86 file: every read they ask for is
taken from the x86 stream as the x86 struct, widened to the Store's layout, handed to the loader and appended to the
output. The loaders decide what comes next from the widened data, as they would in the game.

What a read holds comes from the field its pointer was stored in (layout.py's types). Nothing is guessed: a pointer
without a type, a size that is not whole elements, or a stream position the x86 side does not share stops the run.

References to earlier data are block offsets, and offsets change with the sizes. The x86 position of every load is
tracked beside the Store's, so an x86 offset maps to the element and field it means. The check on that tracking is
the file's own header: each block must end at exactly the size the x86 XFile gives.

Compiled scripts go through script_to_store.py, since their code holds addresses of its own, and the menus' Lua
through hks_to_store.py.

docs/assets/x86-to-store.md has what differs between the two, and what this does not convert yet: menus (menufile
stops the run).
"""
import bisect
import re
import struct
import sys
import types
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE / 'loaders')]
import load  # noqa: E402
import stand_ins as S  # noqa: E402
import fastfile  # noqa: E402
import fastfile_encrypted  # noqa: E402
import hks_to_store  # noqa: E402
import script_to_store  # noqa: E402
import store_assets  # noqa: E402
from layout import Layouts  # noqa: E402
from view import HEADER_STRUCTS  # noqa: E402
from zone import ASSET_TYPES  # noqa: E402

INLINE = (0xFFFFFFFF, 0xFFFFFFFE)
# Files inside a zone with a format of their own: struct -> (how such a file starts, what rewrites it)
FILES = {
    ('struct', 'ScriptParseTree'): (script_to_store.MAGIC, script_to_store.convert),
    ('struct', 'RawFile'): (hks_to_store.MAGIC, hks_to_store.convert),
}
U8, VOID, STRING = ('int', 1, False), ('void',), ('ptr', ('int', 1, True))
VOID_PTR = ('ptr', VOID)
TEMP, INSERT_BLOCK = 0, 5
# MaterialShaderArgument types whose union is a pointer to a literal (1401FB630); the others hold a plain word
LITERAL_ARGUMENTS = (1, 7)
# Unions with pointers in only some members, chosen by the struct that holds them (Widener.choose)
CHOSEN_UNIONS = ('MaterialArgumentDef', 'pathnode_tree_info_t', 'cLeafBrushNodeData_t')
# Integers that are byte offsets between elements of their own array
ELEMENT_OFFSETS = {('GfxAabbTree', 'childrenOffset')}


class ConvertError(ValueError):
    pass


def st(name):
    return ('struct', name)


class Widener:
    """x86 bytes of a type to the Store's. A type compiles to operations: 'copy' (x86 offset, x64 offset, bytes),
    'ptr', 'elements' (ELEMENT_OFFSETS) and 'choose' (CHOSEN_UNIONS)."""

    def __init__(self, pointer):
        self.L, self.pointer, self.compiled = Layouts(), pointer, {}

    def x86(self, t):
        k = t[0]
        if k in ('int', 'float'):
            return t[1]
        if k in ('bool', 'void'):
            return 1 if k == 'bool' else 0
        if k == 'enum':
            return t[2]
        if k == 'ptr':
            return 4
        if k == 'array':
            return self.x86(t[1]) * t[2]
        return self.L.raw[t[1]][1] if t[1] in self.L.raw else 0

    def x64(self, t):
        return self.L.sizeof(t)

    def members(self, name):
        """(name, x86 offset, x64 offset, type, bits) of each member."""
        fields, out = {f.name: f for f in self.L.struct(name).fields}, []
        for offset, text, _ in self.L.raw[name][2]:
            member, t, bits = self.L.decl(text)
            if member not in fields:
                if member in ('uint32_t', 'uint16_t', 'int'):
                    continue        # an unnamed bit field: its named neighbours carry the word
                raise ConvertError(f'{name}.{member} has no Store offset')
            out.append((member, offset, fields[member].offset, t, bits))
        return out

    def ops(self, t):
        if t not in self.compiled:
            self.compiled[t] = self._merge(self._ops(t))
        return self.compiled[t]

    def _ops(self, t):
        if t[0] == 'ptr':
            return [('ptr', 0, 0, 4)]
        if t[0] == 'array':
            a, b = self.x86(t[1]), self.x64(t[1])
            return [(k, x + i * a, y + i * b, n) for i in range(t[2]) for k, x, y, n in self.ops(t[1])]
        if t[0] != 'struct':
            return [('copy', 0, 0, self.x86(t))]
        name, size = t[1], self.x86(t)
        if name in CHOSEN_UNIONS:
            return [('choose', 0, 0, size)]
        members = self.members(name)
        if self.L.raw[name][0] == 'union':
            if not any(k != 'copy' for m in members for k, *_ in self.ops(m[3])):
                return [('copy', 0, 0, size)]
            if size == 4:           # a pointer or a scalar: zero-extended either way
                return [('ptr', 0, 0, 4)]
            raise ConvertError(f'union {name} holds pointers and has no rule')
        out, done = [], set()
        for member, x, y, mt, bits in members:
            if x in done and (bits or mt[0] == 'ptr'):   # a bit field's word, or another name for the pointer
                continue
            done.add(x)
            if (name, member) in ELEMENT_OFFSETS:
                out.append(('elements', x, y, 4))
            else:
                out += [(k, x + i, y + j, n) for k, i, j, n in self.ops(mt)]
        return out

    @staticmethod
    def _merge(ops):
        out = []
        for k, x, y, n in sorted(set(ops)):
            last = out[-1] if out else None
            if last and k == last[0] == 'copy' and last[1] + last[3] == x and last[2] + last[3] == y:
                out[-1] = ('copy', last[1], last[2], last[3] + n)
            else:
                out.append((k, x, y, n))
        return out

    def widen(self, t, count, data, at=0):
        """`count` elements; `at` is where the first lands in the output, for the pointers' callback."""
        a, b, ops = self.x86(t), self.x64(t), self.ops(t)
        if a == b and all(op[0] == 'copy' for op in ops):
            return bytes(data)
        out = bytearray(count * b)
        for i in range(count):
            p, q = i * a, i * b
            for k, x, y, n in ops:
                raw, y = data[p + x:p + x + n], q + y
                if k == 'copy':
                    out[y:y + n] = raw
                elif k == 'ptr':
                    out[y:y + 8] = self.pointer(int.from_bytes(raw, 'little'), at + y).to_bytes(8, 'little')
                elif k == 'elements':
                    offset = int.from_bytes(raw, 'little', signed=True)
                    if offset % a:
                        raise ConvertError(f'{t[1]}: offset {offset:#x} is not whole elements')
                    out[y:y + 4] = (offset // a * b).to_bytes(4, 'little', signed=True)
                else:
                    member = self.choose(t, data[p:p + a])
                    w = self.widen(member, 1, raw[:self.x86(member)], at + y)
                    out[y:y + len(w)] = w
        return bytes(out)

    @staticmethod
    def choose(t, element):
        """The member of a CHOSEN_UNIONS union the element holding it uses, as the Store's loaders choose it."""
        if t == st('MaterialShaderArgument'):
            return VOID_PTR if struct.unpack_from('<H', element)[0] in LITERAL_ARGUMENTS else ('int', 4, False)
        if t == st('cLeafBrushNode_s'):
            leaf = struct.unpack_from('<h', element, 2)[0] > 0
            return st('cLeafBrushNodeLeaf_t' if leaf else 'cLeafBrushNodeChildren_t')
        if t == st('pathnode_tree_t'):      # 1401FDB00
            leaf = struct.unpack_from('<i', element)[0] < 0
            return st('pathnode_tree_nodes_t') if leaf else ('array', ('ptr', st('pathnode_tree_t')), 2)
        raise ConvertError(f'{t} holds a union with no rule')

    def inner(self, t, offset):
        """The Store offset of x86 `offset` inside t."""
        if offset == 0 or t[0] in ('int', 'float', 'enum'):
            return offset
        if t[0] == 'array':
            size = self.x86(t[1])
            return offset // size * self.x64(t[1]) + self.inner(t[1], offset % size)
        if t[0] == 'struct':
            for _, x, y, mt, _ in self.members(t[1]):
                if x <= offset < x + self.x86(mt):
                    return y + self.inner(mt, offset - x)
        raise ConvertError(f'offset {offset:#x} into {t}')

    def at(self, t, offset):
        """Every type that starts at the Store offset inside t, outermost first."""
        out = [t] if offset == 0 else []
        if t[0] == 'array':
            return out + self.at(t[1], offset % self.x64(t[1]))
        if t[0] == 'struct' and t[1] in self.L.raw:
            for f in self.L.struct(t[1]).fields:
                if f.offset <= offset < f.offset + self.x64(f.type):
                    out += self.at(f.type, offset - f.offset)
        return out


# Reads the Store's loaders inline instead of calling Load_Stream: function -> (type of the fixed part, its x86 bytes,
# type of what follows in place, or None where that is raw data). Each fixed part's x64 form pads to 8 at its end.
INLINE_READS = {
    '1401F9770': (('array', U8, 4), 4, None),                              # XAnimPartTrans: size, smallTrans
    '1401F9440': (('array', U8, 4), 4, None),                              # XAnimDeltaPartQuat: size
    '1401F9230': (('array', U8, 4), 4, None),                              # XAnimDeltaPartQuat2: size
    '1401F9670': (st('XAnimPartTransFrames'), 0x1C, None),                 # mins, size, frames; then the indices
    '1401F9300': (st('XAnimDeltaPartQuatDataFrames'), 4, None),            # frames; then the indices
    '1401F90F0': (st('XAnimDeltaPartQuatDataFrames2'), 4, None),
    '1401FB0E0': (('array', U8, 12), 12, None),                            # GfxImageLoadDef; then the pixels
    '1401FB840': (st('MaterialTechnique'), 8, st('MaterialPass')),         # name, flags, passCount; then the passes
}
HEADERS = {st(name) for name in HEADER_STRUCTS.values()}
FX_TOTAL_SIZE = next(f.offset for f in Layouts().struct('FxEffectDef').fields if f.name == 'totalSize')
ALIGNMENT = re.compile(r'_ld\(0x143dea2c0, 8, (False|True)\)(, 64\)|\))* ?\+ \((0x[0-9a-f]+|\d+)\)')


class Converter(load.ZoneLoad):
    """edits: {name of a script or raw file: function from its Store form to what to put there instead}.
    added: {name: Store form} of compiled scripts to add to the zone, behind its own assets.
    copies: [(kind, name, store_assets.Source)] of assets to add from Store zones, behind those."""

    def __init__(self, data, backing, edits=None, added=None, copies=()):
        super().__init__(data, backing)
        self.copies, self.source = list(copies), None   # source: the zone the asset being loaded is copied from
        self.copied, self.reference = {}, None      # what is loaded here -> where it is there; a name to write
        self.behind = None                          # (here, there) of what follows an inline read in place
        self.edits, self.added = dict(edits or {}), dict(added or {})
        self.adding = False                         # the asset being loaded is one of `added` or `copies`: x86 has none
        self.W = Widener(self._pointer)
        self.xfile = fastfile.parse_xfile(data)
        self.out = []                               # the Store zone, read by read
        self.block, self.stack = INSERT_BLOCK, []
        self.x86_pos, self.x64_pos = [0] * 8, [0] * 8
        self.x86_end, self.x64_end = [0] * 8, [0] * 8
        self.loads = [[] for _ in range(8)]         # per block: (x86 start, x86 size, Store start, type)
        self.region_starts, self.regions = [], {}   # what is loaded where in the Store's memory: start -> (size, type)
        self.late = {}                              # copied data of blocks 3 and 4, which is read after the rest
        self.waiting, self.stale = {}, []           # references whose target is not loaded yet
        self.align = self.forced = self.follows = self.current = None
        self.delayed = {}
        self.file = None                            # the file of FILES being loaded: (its x86 bytes, its Store form)
        self.assets_open = []                       # assets being loaded: [header address, its read, growth]
        self.block_sizes = [min(2 * n + 0x1000000, 0x1FFFFFF0) for n in self.xfile['blockSize']]
        self._bind()

    def _bind(self):
        """The generated loaders, telling this class about every alignment and block switch."""
        lines = []
        for line in load.GENERATED.read_text().split('\n'):
            m = ALIGNMENT.search(line)
            if m and int(m[3], 0) & (int(m[3], 0) + 1) == 0:
                line = line.replace(f'_ld(0x143dea2c0, 8, {m[1]})', f'_align({m[3]})', 1)
            lines.append(line)
        gen = types.ModuleType('loaders_gen')
        exec(compile('\n'.join(lines), 'loaders_gen.py', 'exec'), gen.__dict__)
        hooks = self.M.hooks
        self.M = load.Runtime(self.mem, gen.FUNCS, hooks)
        gen.bind(self.M, hooks)
        gen._align = self._align
        self._direct = lambda va, args: gen.FUNCS[va](*args)
        store_push, store_pop = gen.F_140218420, gen.F_1402184B0

        def push(block=0, *_):
            self._settle()
            store_push(block)
            self.stack.append((self.block, self.x86_pos[block], self.x64_pos[block]))
            self.block = block

        def pop(*_):
            self._settle()
            store_pop()
            block, x86, x64 = self.stack.pop()
            if self.block == TEMP:
                self.x86_pos[TEMP], self.x64_pos[TEMP] = x86, x64
            self.block = block
        gen.F_140218420 = gen.FUNCS[S.PUSH_STREAM] = push
        gen.F_1402184B0 = gen.FUNCS[S.POP_STREAM] = pop

    # --- the two streams ---
    def _stream(self):
        return self._r(S.STREAM_POS, '<Q')[0]

    def _align(self, mask):
        self._settle()
        self.align = mask
        return self._stream()

    def _settle(self):
        """Account for an allocation that no load followed: DB_InsertPointer's slot, or an empty array."""
        b, now = self.block, self._stream() - self.blocks[self.block]
        if self.align is not None:
            mask, start = self.align, (self.x64_pos[b] + self.align) & ~self.align
            if now == start + 8 and mask == 7 and b == INSERT_BLOCK:
                x86 = (self.x86_pos[b] + 3) & ~3
                self._place(x86, 4, start, 8, VOID_PTR)
            elif now == start:
                self._place((self.x86_pos[b] + mask) & ~mask, 0, start, 0, U8)
            self.align = None
        if now != self.x64_pos[b]:
            raise ConvertError(f'block {b} is at {now:#x}, expected {self.x64_pos[b]:#x}')

    def _place(self, x86, x86_size, x64, x64_size, t):
        b = self.block
        if self.adding:
            self.x64_pos[b] = x64 + x64_size
            self.x64_end[b] = max(self.x64_end[b], self.x64_pos[b])
            return
        if b != TEMP and x86_size:
            self.loads[b].append((x86, x86_size, x64, t))
        self.x86_pos[b], self.x64_pos[b] = x86 + x86_size, x64 + x64_size
        self.x86_end[b] = max(self.x86_end[b], self.x86_pos[b])
        self.x64_end[b] = max(self.x64_end[b], self.x64_pos[b])

    def _next(self, ptr):
        """Where the x86 loader puts what the Store's puts at ptr: (x86 position, Store position)."""
        b, mask = self.block, self.align or 0
        x64 = (self.x64_pos[b] + mask) & ~mask
        if ptr != self.blocks[b] + x64:
            raise ConvertError(f'load at {ptr:#x}, the stream is at {self.blocks[b] + x64:#x}')
        self.align = None
        return (self.x86_pos[b] + mask) & ~mask, x64

    # --- references ---
    def _alias(self, value):
        """An x86 block offset as the Store's, or None while its target is not loaded."""
        block, offset = (value - 1) >> 29, (value - 1) & 0x1FFFFFFF
        loads = self.loads[block]
        i = bisect.bisect_right(loads, (offset, 1 << 40)) - 1
        if i < 0 or offset >= loads[i][0] + loads[i][1]:
            return None
        x86, _, x64, t = loads[i]
        n = self.W.x86(t)
        return (block << 29 | x64 + (offset - x86) // n * self.W.x64(t) + self.W.inner(t, (offset - x86) % n)) + 1

    def _pointer(self, value, at):
        if value == 0 or value in INLINE:
            return value
        alias = self._alias(value)
        if alias is None:
            self.waiting[self.base + at] = (len(self.out), at, value)
            return value
        return alias

    def _in(self, lo, hi):
        if hi - lo > 8 * len(self.waiting):
            return [a for a in self.waiting if lo <= a < hi]
        return [a for a in range(lo, hi, 4) if a in self.waiting]

    def _resolve(self, lo, hi):
        """Fill in the references in [lo, hi), which a loader is about to use, that can be by now."""
        for a in self._in(lo, hi):
            read, at, value = self.waiting[a]
            alias = self._alias(value)
            if alias is not None:
                self._w(a, '<Q', alias)
                self.out[read][at:at + 8] = alias.to_bytes(8, 'little')
                del self.waiting[a]

    # --- types ---
    def _region(self, start, size, t):
        """Note what is loaded at [start, start + size), over whatever was there."""
        starts = self.region_starts
        i = j = bisect.bisect_left(starts, start)
        while j < len(starts) and starts[j] < start + size:
            del self.regions[starts[j]]
            j += 1
        starts[i:j] = [start]
        self.regions[start] = (size, t)
        if i and starts[i - 1] + self.regions[starts[i - 1]][0] > start:
            self.regions[starts[i - 1]] = (start - starts[i - 1], self.regions[starts[i - 1]][1])

    def _element(self, a):
        """(type, start of the element) of the region a lies in."""
        i = bisect.bisect_right(self.region_starts, a) - 1
        if i < 0 or a >= self.region_starts[i] + self.regions[self.region_starts[i]][0]:
            raise ConvertError(f'{a:#x} is in nothing loaded')
        start, t = self.region_starts[i], self.regions[self.region_starts[i]][1]
        return t, a - (a - start) % (self.W.x64(t) or 1)

    def _pointee(self, ptr, size):
        """What the field that was just given ptr points at."""
        field = self.mem.last_store.get(ptr)
        if field is None:
            raise ConvertError(f'no field points at {ptr:#x}')
        t, element = self._element(field)
        found = []
        for f in self.W.at(t, field - element):
            if f[0] == 'ptr' and f[1] not in found:
                found.append(f[1])
        typed = [f for f in found if f != VOID]
        if found and all(f[0] not in ('struct', 'ptr') and all(op[0] == 'copy' for op in self.W.ops(f)) for f in typed):
            return U8                               # plain data (or void *): the same bytes in both
        if len(typed) > 1 and t == st('FxElemDef'):  # its visuals, as 1401FE610 chooses them
            offsets = {f.name: f.offset for f in self.W.L.struct('FxElemDef').fields}
            kind, count = (self._r(element + offsets[n], '<B')[0] for n in ('elemType', 'visualCount'))
            if kind == 11:
                return st('FxElemMarkVisuals')
            if count > 1:
                return st('FxElemVisuals')
        if len(typed) > 1 and t == st('pathnode_tree_t') and self._r(element, '<i')[0] < 0:
            return U8                               # a leaf's node indexes (1401FD9F0)
        if len(typed) > 1:
            typed = [f for f in typed if self.W.x64(f) == size]
        if len(typed) != 1:
            raise ConvertError(f'{size:#x} bytes for a field of {t}: {found}')
        return typed[0]

    # --- the stand-ins ---
    def _load_stream(self, M, args):
        start, ptr, size = args[0] & 0xFF, args[1], args[2] & 0xFFFFFFFF
        if size >= 0x80000000:
            raise ConvertError(f'Load_Stream of {size:#x}')
        if not start and self.waiting:
            self._resolve(ptr, ptr + size)
        if not start or not size:
            return super()._load_stream(M, args)
        if self.forced:
            t = self.forced
        elif self.follows and self.follows[0] == ptr:
            t = self.follows[1]
        else:
            t = self._pointee(ptr, size)
        self.follows = None
        if not self.W.x64(t):
            t = U8
        if size % self.W.x64(t):
            raise ConvertError(f'{size:#x} bytes is not whole elements of {t}')
        count = size // self.W.x64(t)
        x86_size = count * self.W.x86(t)
        if self.file:
            x86_size = len(self.file[0])
        elif self.forced == st('XAsset'):
            x86_size -= (len(self.added) + len(self.copies)) * self.W.x86(t)
        x86, x64 = self._next(ptr)
        if self.block == TEMP and t in HEADERS:
            self.assets_open.append([ptr, len(self.out), 0])
        if self.assets_open and not self.source:
            self.assets_open[-1][2] += size - x86_size
        self._place(x86, x86_size, x64, size, t)
        self._region(ptr, size, t)
        if self.block == 7:                         # nothing is read and the position stays (load.py)
            self.x86_pos[7], self.x64_pos[7] = x86, x64
        self.delayed[ptr] = self.current = (t, count)
        result = super()._load_stream(M, args)
        self.current = None
        if self.block not in (3, 4):
            del self.delayed[ptr]
        elif self.source:
            self.late[ptr] = self.source.mem.read(self._origin(ptr), size)
        return result

    def _link(self, M, args):
        header, read, growth = self.assets_open.pop()
        kind, linked = self._r(args[0], '<I4xQ')
        if linked != header:
            raise ConvertError(f'{ASSET_TYPES[kind]} at {linked:#x} linked, {header:#x} was loaded')
        if ASSET_TYPES[kind] == 'fx':
            # the size of the effect's own data, which grows with its pointers; 0 for one the zone only names
            size = self._r(header + FX_TOTAL_SIZE, '<I')[0]
            if size:
                size = struct.pack('<I', size + growth)
                self.mem.write(header + FX_TOTAL_SIZE, size)
                self.out[read][FX_TOTAL_SIZE:FX_TOTAL_SIZE + 4] = size
        return super()._link(M, args)

    def _read(self, M, args):
        ptr, size = args[0], args[1] & 0xFFFFFFFF
        if self.current:
            t, count = self.current
        elif ptr in self.delayed:
            t, count = self.delayed[ptr]
        else:
            return self._read_inline(ptr, size)
        if self.file:
            return self._take_file(ptr, size)
        return self._take(ptr, size, t, count, count * self.W.x86(t))

    def _read_inline(self, ptr, size):
        frame, name = sys._getframe(), None
        while frame and name is None:
            code = frame.f_code.co_name
            name = code[2:] if code.startswith('F_') and code != 'F_140218530' else None
            frame = frame.f_back
        if name not in INLINE_READS:
            raise ConvertError(f'{name} reads {size:#x} bytes inline and has no rule')
        t, n, following = INLINE_READS[name]
        x86, x64 = self._next(ptr)
        self._place(x86, n, x64, size, t)
        self._region(ptr, size, t)
        self.follows = (ptr + size, following or U8)
        if self.source:
            self.behind = ptr + size, self._origin(ptr) + size
        return self._take(ptr, size, t, 1, n, part=True)

    def _take(self, ptr, size, t, count, n, part=False):
        """Read n x86 bytes, `count` of t (or, with `part`, the start of one), and give the loader their Store form."""
        if self.source or ptr in self.late:
            return self._copy(ptr, size, t)
        data = self.data[self.pos:self.pos + n]
        if len(data) != n:
            raise EOFError(f'the x86 zone ends inside {count} of {t}')
        for a in self._in(ptr, ptr + size):         # loaded over: the old references matter only to the output now
            self.stale.append(self.waiting.pop(a))
        self.base = ptr
        if t in FILES and not part:
            data = self._open_file(t, data)
        wide = self.W.widen(t, count, data.ljust(self.W.x86(t) * count, b'\0'))
        if not part and len(wide) != size:
            raise ConvertError(f'{count} of {t} is {len(wide):#x} bytes, the Store reads {size:#x}')
        wide = wide[:size].ljust(size, b'\0')
        self.pos += n
        self.mem.write(ptr, wide)
        self.out.append(bytearray(wide))
        return 0

    # --- copies from a Store zone ---
    def _origin(self, ptr):
        """Where the source has what is loaded at ptr."""
        if self.behind and self.behind[0] == ptr:
            return self.behind[1]
        field = self.mem.last_store[ptr]
        start = self.region_starts[bisect.bisect_right(self.region_starts, field) - 1]
        return self.source._r(self.copied[start] + field - start, '<Q')[0]

    def _copy(self, ptr, size, t):
        if ptr in self.late:                        # read after everything else (blocks 3 and 4)
            data = bytearray(self.late.pop(ptr))
        else:
            origin = self._origin(ptr)
            data = bytearray(self.source.bytes_at(origin, size))
            stride = self.W.x64(t)
            if t in HEADERS and len(self.assets_open) > 1:
                kind = next(k for k, name in HEADER_STRUCTS.items() if st(name) == t)
                at = store_assets.name_offset(self.W.L, kind)
                name = self.source._cstr(self.source._r(origin + at, '<Q')[0]).lstrip(b',')
                self.reference = ptr + at, b',' + name
                data = bytearray(size)
                data[at:at + 8] = INLINE[0].to_bytes(8, 'little')
            else:
                for q in range(0, size, stride):
                    for y in self._pointers(t, data[q:q + stride]):
                        if any(data[q + y:q + y + 8]):
                            data[q + y:q + y + 8] = INLINE[0].to_bytes(8, 'little')
            self.copied[ptr] = origin
        self.mem.write(ptr, bytes(data))
        self.out.append(data)
        return 0

    def _pointers(self, t, element):
        """The Store offsets of the pointers in a Store element of t."""
        for k, _, y, _ in self.W.ops(t):
            if k == 'ptr':
                yield y
            elif k == 'choose':
                yield from (y + i for i in self._pointers(self.W.choose(t, element), element[y:]))

    def _load_copy(self, kind, name, source):
        self.source, self.reference, self.behind = source, None, None
        at = store_assets.name_offset(self.W.L, kind)
        header = source.find(kind, name, at)
        self.copied = {self._r(S.VAR_XASSET_HEADER, '<Q')[0]: self.pool_alloc(16)}
        source._w(self.copied[self._r(S.VAR_XASSET_HEADER, '<Q')[0]], '<Q', header)
        self.M.call(S.LOAD_XASSET_HEADER, [])

    def _open_file(self, t, header):
        """A ScriptParseTree or RawFile with the length of its file's Store form. Its name and the file follow it."""
        name, length, buffer = struct.unpack('<3I', header)
        if buffer not in INLINE:
            return header
        start = self.pos + len(header)
        if name in INLINE:
            start = self.data.index(b'\0', start) + 1
        file = self.data[start:start + length + 1]          # and the zero after it (14020B2C0)
        magic, rewrite = FILES[t]
        if not file.startswith(magic):
            return header                                   # text, the same in both
        try:
            converted = file
            if not self.adding:
                converted = rewrite(file[:-1]) + file[-1:]
                if name in INLINE:
                    edit = self.edits.pop(self.data[self.pos + len(header):start - 1].decode('latin1'), None)
                    if edit:
                        converted = edit(converted[:-1]) + converted[-1:]
        except (script_to_store.ScriptError, hks_to_store.LuaError) as error:
            raise ConvertError(str(error)) from error
        self.file = file, converted
        return struct.pack('<3I', name, len(converted) - 1, buffer)

    def _take_file(self, ptr, size):
        file, converted = self.file
        self.file = None
        if self.data[self.pos:self.pos + len(file)] != file or size != len(converted):
            raise ConvertError(f'a file of {size:#x} bytes is not where its header says')
        self.pos += len(file)
        self.mem.write(ptr, converted)
        self.out.append(bytearray(converted))
        return 0

    def _read_string(self, M, args):
        ptr = self._r(args[0], '<Q')[0]
        x86, x64 = self._next(ptr)
        if self.source:
            if self.reference and self.reference[0] == args[0]:
                text, self.reference = self.reference[1] + b'\0', None
            else:
                text = self.source._cstr(self._origin(ptr)) + b'\0'
            self._insert(self.pos, text)            # for load.ZoneLoad's, which reads it from there
        end = self.data.index(b'\0', self.pos) + 1
        n = end - self.pos
        self._place(x86, n, x64, n, U8)
        self._region(ptr, n, U8)
        self.out.append(bytearray(self.data[self.pos:end]))
        return super()._read_string(M, args)

    # --- DB_LoadXFile's tail, as load.ZoneLoad.run ---
    def _array(self, field, t, count):
        ptr = (self._align(3) + 3) & ~3
        self._w(S.STREAM_POS, '<Q', ptr)
        self._w(field, '<Q', ptr)
        self.forced = t
        self.M.call(S.LOAD_STREAM, [1, ptr, count * self.W.x64(t)])
        self.forced = None
        return ptr

    def run(self):
        table, at = S.POOL, S.BLOCKS
        self.blocks = []
        for i, size in enumerate(self.block_sizes):
            self.blocks.append(at)
            self._w(table + 16 * i, '<QI', at, size)
            self._w(S.BLOCK_POS + 8 * i, '<Q', at)
            at += (size + 0x1FFFF) & ~0xFFFF
        listing = S.ASSET_LIST
        for a, fmt, v in ((S.BLOCKS_VAR, '<Q', table), (S.DELAY_COUNT, '<I', 0), (S.STREAM_STACK_DEPTH, '<I', 1),
                          (S.STREAM_POS, '<Q', self.blocks[5]), (S.STREAM_STACK, '<Q', self.blocks[5]),
                          (S.STREAM_STACK + 8, '<I', 0), (S.STREAM_POS_INDEX, '<I', 5), (S.BLOCK_POS + 40, '<Q', 0),
                          (S.VAR_ASSET_LIST, '<Q', listing)):
            self._w(a, fmt, v)
        self._take(listing, 0x30, st('XAssetList'), 1, 0x18)
        strings, _, depends, _, assets, _ = struct.unpack('<I4xQI4xQI4xQ', self.mem.read(listing, 0x30))
        for field, count in ((listing + 8, strings), (listing + 0x18, depends)):
            if not self._r(field, '<Q')[0]:
                continue
            ptr = self._array(field, STRING, count)
            for a in range(ptr, ptr + 8 * count, 8):
                self._w(S.VAR_XSTRING, '<Q', a)
                self.M.call(S.LOAD_XSTRING_VAR, [])
                if field == listing + 8:            # script strings become their ids
                    text = self._r(a, '<Q')[0]
                    self._w(a, '<Q', self._sl(None, [text, 0, len(self._cstr(text)) + 1]) if text else 0)
        more = ['scriptparsetree'] * len(self.added) + [kind for kind, _, _ in self.copies]
        if more:
            count = struct.pack('<I', assets + len(more))
            self.mem.write(listing + 0x20, count)
            self.out[0][0x20:0x24] = count
            self._insert(self.pos + 8 * assets, b''.join(struct.pack('<2I', ASSET_TYPES.index(kind), INLINE[0])
                                                         for kind in more))
        ptr = self._array(listing + 0x28, st('XAsset'), assets + len(more))
        copies = ptr + 16 * (assets + len(self.added))
        for a in range(ptr, ptr + 16 * (assets + len(more)), 16):
            kind = self._r(a, '<I')[0]
            if a >= ptr + 16 * assets:
                self.adding = True
            if a == ptr + 16 * assets:
                self._insert(self.pos, b''.join(
                    struct.pack('<3I', INLINE[0], len(script), INLINE[0])
                    + name.encode('latin1') + b'\0' + script + b'\0'
                    for name, script in self.added.items()))
            self._w(S.VAR_XASSET, '<Q', a)
            self._w(S.VAR_XASSET_HEADER, '<Q', a + 8)
            self._region(a + 8, 8, ('ptr', st(HEADER_STRUCTS[ASSET_TYPES[kind]])))
            self._resolve(a + 8, a + 16)
            try:
                if a >= copies:
                    self._load_copy(*self.copies[(a - copies) // 16])
                else:
                    self.M.call(S.LOAD_XASSET_HEADER, [])
                self._settle()
            except (ConvertError, EOFError) as error:
                raise ConvertError(f'asset {(a - ptr) // 16} ({ASSET_TYPES[kind]}): {error}') from error
            self.assets.append((kind, self._r(a + 8, '<Q')[0]))
        self.adding, self.source = False, None
        for k in range(self._r(S.DELAY_COUNT, '<I')[0]):
            self._read(self.M, self._r(S.DELAY_ARRAY + 16 * k, '<QI'))
        self._check()
        return self

    def _insert(self, at, data):
        self.data = self.data[:at] + data + self.data[at:]

    def _check(self):
        if self.edits:
            raise ConvertError(f'the zone has no {", ".join(self.edits)}')
        left = 0
        for read, at, value in list(self.waiting.values()) + self.stale:
            alias = self._alias(value)
            if alias is None:
                left += 1
            else:
                self.out[read][at:at + 8] = alias.to_bytes(8, 'little')
        if left:
            raise ConvertError(f'{left} references point at nothing loaded')
        if self.pos != len(self.data):
            raise ConvertError(f'{len(self.data) - self.pos:#x} bytes of the x86 zone were not read')
        want = self.xfile['blockSize']
        for b in range(1, 8):       # the temp block's size in the files is a little over what the loaders use
            if self.x86_end[b] != want[b]:
                raise ConvertError(f'block {b} ends at {self.x86_end[b]:#x}, the XFile says {want[b]:#x}')

    def zone(self):
        """The Store zone data, XFile included."""
        body = b''.join(self.out)
        sizes = [self.x64_end[TEMP] + 0x40] + self.x64_end[1:]
        return struct.pack('<10I', len(body), self.xfile['externalSize'], *sizes) + body


def write_fastfile(zone, level=6):
    """The zone as a Store fastfile (docs/assets/zones.md, sections 1 and 2)."""
    out, pos = bytearray(b'TAffu100' + struct.pack('<I', fastfile.VERSION)), 0

    def length(n):
        if len(out) % fastfile.RING > fastfile.RING - 4:
            out.extend(bytes(fastfile.RING - len(out) % fastfile.RING))
        out.extend(struct.pack('<I', n))
    while pos < len(zone):
        size = fastfile.MAX_BLOCK_OUT
        while True:
            deflate = zlib.compressobj(level, zlib.DEFLATED, -15)
            block = deflate.compress(zone[pos:pos + size]) + deflate.flush()
            if len(block) <= fastfile.MAX_BLOCK_IN:
                break
            size -= 0x100           # data that does not compress: a smaller block
        length(len(block))
        out += block
        pos += size
    length(0)
    return bytes(out + bytes(0x40 + -len(out) % 0x40))


def convert(data, name, backing, edits=None, added=None, copies=(), change=None):
    """An x86 fastfile's bytes to the Store's zone data; `edits`, `added` and `copies` as Converter has them. `change`
    is given the x86 zone data first, and returns what to convert."""
    zone = fastfile_encrypted.read_zone(data, name)
    if zone['order'] != '<':
        raise ConvertError('a console zone: only x86 zones are converted')
    data = change(zone['data']) if change else zone['data']
    return Converter(data, backing, edits, added, copies).run().zone()


def main(argv):
    if len(argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    source = Path(argv[2])
    zone = convert(source.read_bytes(), source.stem, load.image(argv[1]))
    Path(argv[3]).write_bytes(write_fastfile(zone))
    print(f'{source.name}: {len(zone)} bytes of Store zone data in {argv[3]}')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
