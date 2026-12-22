#!/usr/bin/env python3
"""Load a Store zone with the Store exe's own loaders, decompiled and run as Python (docs/assets/loader-translation.md).

    python3 tools/assets/loaders/load.py <t6mp_msstore exe> <zone.ff> [...]

Everything that reads the zone is t6mp_msstore's code as Ghidra decompiled it (analysis/t6mp_msstore/pseudocode), run
with the decompiler's types: by default as the generated reader (analysis/t6mp_msstore/assets/loaders_gen.py, written
by generate.py), or with generated=False as closures compiled at run time by compiler.py, the reference the generated
reader is checked against (tests/assets/loaders_gen_check.py). Only the stand-ins in stand_ins.py are Python. Memory
starts zeroed: the blocks are allocated at stand_ins.BLOCKS, the exe's globals at their own addresses. The exe image
backs memory, as mapped at its base: the loaders read tables from it (e.g. the asset-name functions at 1408E7840).
"""
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import stand_ins as S  # noqa: E402
from c_model import Mem  # noqa: E402
from compiler import Machine  # noqa: E402
from runtime import Runtime, Untranslated  # noqa: E402
from source import pseudocode, recorded_types  # noqa: E402
import fastfile  # noqa: E402  (tools/assets/fastfile.py)
from zone import ASSET_TYPES  # noqa: E402

_SOURCE = None
_GENERATED = None
GENERATED = Path(__file__).resolve().parents[3] / 'analysis' / 't6mp_msstore' / 'assets' / 'loaders_gen.py'


def generated_module():
    """A fresh instance of the generated reader (it binds one runtime at a time)."""
    import importlib.util
    spec = importlib.util.spec_from_file_location('loaders_gen', GENERATED)
    gen = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(gen)
    return gen


class WatchedMem(Mem):
    """Memory that remembers where each 8-byte value was last stored. The loaders store a pointer field's new value
    (the stream position) just before they load what it points at, so the store tells which field an allocation
    belongs to (ZoneLoad.field_sizes)."""

    def __init__(self, backing=None):
        super().__init__(backing)
        self.last_store = {}

    def write(self, a, b):
        # only stores into zone data (the blocks and the pools), not into the exe's globals (the loaders' varX
        # pointers and the stream position hold the same value) or the C stack
        if len(b) == 8 and S.POOL <= a < S.STACK_TOP:
            self.last_store[int.from_bytes(b, 'little')] = a
        super().write(a, b)


def image(path):
    """The exe mapped at its base, for Mem's backing: page address -> bytes."""
    import pefile
    pe = pefile.PE(path, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    img = bytearray(pe.OPTIONAL_HEADER.SizeOfImage)
    raw = pe.__data__
    img[:pe.OPTIONAL_HEADER.SizeOfHeaders] = raw[:pe.OPTIONAL_HEADER.SizeOfHeaders]
    for sec in pe.sections:
        n = min(sec.SizeOfRawData, sec.Misc_VirtualSize)
        img[sec.VirtualAddress:sec.VirtualAddress + n] = raw[sec.PointerToRawData:sec.PointerToRawData + n]
    img = bytes(img)

    def backing(page, size):
        o = page - base
        if 0 <= o < len(img):
            return img[o:o + size].ljust(size, b'\0')
        return None
    return backing


class ZoneLoad:
    def __init__(self, data, backing=None, generated=True):
        global _SOURCE
        if _SOURCE is None and not generated:
            _SOURCE = (pseudocode(), recorded_types())
        self.mem = WatchedMem(backing)
        # pointer field address -> bytes the loaders loaded for it (zero for an empty array); how many elements a
        # pointer has (tools/assets/view.py). Fields inside a header are moved to its pool copy when it is linked.
        self.field_sizes = {}
        # texture field address -> the GfxImageLoadDef bytes (header and data) it held when the texture creator ran
        # (stand_ins.CREATE_TEXTURE); moved with the header when it is linked
        self.load_defs = {}
        self.data = data
        self.pos = fastfile.XFILE_SIZE          # the XFile header is read by DB_LoadXFile before the blocks exist
        xfile = fastfile.parse_xfile(data)
        self.block_sizes = xfile['blockSize']
        self.assets = []
        self.linked = []      # (type, header) as each loader added it
        self.entries = S.POOL + 0x100000   # the asset pools (stand-ins); grows without bound
        self.script_strings, self._sl_ids = [None], {}
        self.missing_headers = []
        self.missing = []     # (type, name) of each asset a loader asked for by name that this load did not link
        hooks = {S.STRINGTABLE_COMPARE: self._stringtable_compare, S.FIND_HEADER: self._find, S.SL_GET_STRING: self._sl, S.LINK_ASSET: self._link, S.READ: self._read, S.READ_STRING: self._read_string, 'qsort': self._qsort,
                 S.THREAD_ID: lambda M, a: 1}
        # every Load_Stream that allocates (atStreamStart set, a size): what the loaders put where, so a view can
        # tell how many elements a pointer points at (tools/assets/view.py). block 7 never allocates.
        self.allocations = {}         # address -> (size, block)
        hooks[S.LOAD_STREAM] = self._load_stream
        hooks[S.CREATE_TEXTURE] = self._create_texture
        for a, (_, v) in S.RETURNS.items():
            hooks[a] = lambda M, args, v=v: v
        for n in S.NO_OPS:
            hooks[n] = lambda M, a: 0

        if generated:
            gen = generated_module()
            self.M = Runtime(self.mem, gen.FUNCS, hooks)
            gen.bind(self.M, hooks)
            self._direct = lambda va, args: gen.FUNCS[va](*args)
            return
        src, rec = _SOURCE

        def translated(va):
            return va in S.TRANSLATED_OUTSIDE or any(a <= va < b for a, b in S.TRANSLATED_RANGES)
        self.M = Machine(self.mem, lambda va: src.get(va) if translated(va) else None, hooks, rec)
        func = self.M.func

        def checked(va):
            if not translated(va):
                raise Untranslated(f'{va:X} is outside the translated loaders and has no stand-in (stand_ins.py)')
            return func(va)
        self.M.func = checked
        self._direct = lambda va, args: checked(va).run(args)

    # --- stand-ins ---
    def _read(self, M, args):
        dst, size = args[0], args[1] & 0xFFFFFFFF
        if size >= 0x80000000:
            return 0
        if self.pos + size > len(self.data):
            raise EOFError(f'zone ends at {len(self.data):#x}; read of {size:#x} at {self.pos:#x}')
        self.mem.write(dst, self.data[self.pos:self.pos + size])
        self.pos += size
        return 0

    def _load_stream(self, M, args):
        start, ptr, size = args[0] & 0xFF, args[1], args[2] & 0xFFFFFFFF
        if start and 0 < size < 0x80000000 and self._r(S.STREAM_POS_INDEX, '<I')[0] == 7:
            # the jump table's entry for block 7 (1402185EC) is `xor al, al; ret` (14021857C): nothing is read and the
            # position stays. Ghidra took the entry for data, so the generated code cannot express it
            return 0
        if start and size < 0x80000000:
            if size:
                self.allocations[ptr] = (size, self._r(S.STREAM_POS_INDEX, '<I')[0])
            field = self.mem.last_store.get(ptr)
            if field is not None:
                self.field_sizes[field] = size
        return self._direct(S.LOAD_STREAM, args)

    def _create_texture(self, M, args):
        field = self._r(S.TEXTURE_FIELD, '<Q')[0]
        load_def = self._r(self._r(S.LOAD_DEF, '<Q')[0], '<Q')[0]
        if field and load_def:
            # GfxImageLoadDef: levelCount u8, flags u8, format i32 at 4, resourceSize i32 at 8, data at 12
            size = self._r(load_def + 8, '<I')[0]
            self.load_defs[field] = bytes(self.mem.read(load_def, 12 + size))
        return self._direct(S.CREATE_TEXTURE, args)

    def _read_string(self, M, args):
        dst = self._r(args[0], '<Q')[0]
        end = self.data.index(b'\0', self.pos) + 1
        self.allocations[dst] = (end - self.pos, self._r(S.STREAM_POS_INDEX, '<I')[0])
        self.field_sizes[args[0]] = end - self.pos
        self.mem.write(dst, self.data[self.pos:end])
        self._w(S.STREAM_POS, '<Q', self._r(S.STREAM_POS, '<Q')[0] + end - self.pos)
        self.pos = end
        return 0

    def _sl(self, M, args):
        text = self.mem.read(args[0], args[2] & 0xFFFFFFFF).rstrip(b'\0')
        i = self._sl_ids.get(text)
        if i is None:
            i = self._sl_ids[text] = len(self.script_strings)
            self.script_strings.append(text)
        return i

    def _cstr(self, a):
        out = bytearray()
        while a and len(out) < 4096:
            b = self.mem.read(a, 64)
            i = b.find(b'\0')
            out += b if i < 0 else b[:i]
            if i >= 0:
                break
            a += 64
        return bytes(out)

    def _find(self, M, args):
        t, name = args[0] & 0xFFFFFFFF, self._cstr(args[1])
        for lt, header in reversed(self.linked):
            if lt == t and header and self._cstr(self._r(header, '<Q')[0]) == name:
                return header
        h = self.pool_alloc(0x400)
        self._w(h, '<Q', args[1])
        self.missing.append((t, name))
        self.missing_headers.append(h)
        return h

    def _link(self, M, args):
        t, header = self._r(args[0], '<I4xQ')
        size = self.header_size(t)
        copy = self.pool_alloc(size)
        self.mem.write(copy, self.mem.read(header, size))
        # the header's fields move with it; the temp block it came from is reused by the next asset, so the old
        # addresses must not keep them
        for f in [f for f in self.field_sizes if header <= f < header + size]:
            self.field_sizes[copy + f - header] = self.field_sizes.pop(f)
        for f in [f for f in self.load_defs if header <= f < header + size]:
            self.load_defs[copy + f - header] = self.load_defs.pop(f)
        e = self.pool_alloc(0x18)
        self._w(e, '<I4xQ', t, copy)
        self.linked.append((t, copy))
        return e

    def header_size(self, t):
        # each handler is `mov eax, <size>; ret` (B8 imm32 C3); Ghidra made functions of only some of them
        code = self.mem.read(self._r(S.SIZE_HANDLERS + 8 * t, '<Q')[0], 6)
        if code[0] != 0xB8 or code[5] != 0xC3:
            raise RuntimeError(f'size handler of type {t} is not mov eax, imm32; ret: {code.hex()}')
        return int.from_bytes(code[1:5], 'little')

    def pool_alloc(self, n):
        a = self.entries
        self.entries += (n + 15) & ~15
        return a

    def _stringtable_compare(self, M, args):
        a, b = self._r(args[0], '<h')[0], self._r(args[1], '<h')[0]
        table = self._r(S.STRINGTABLE_SORTING, '<Q')[0]
        cells = self._r(table + 0x10, '<Q')[0]
        ha, hb = self._r(cells + 16 * a + 8, '<i')[0], self._r(cells + 16 * b + 8, '<i')[0]
        if ha != hb:
            return -1 if ha < hb else 1
        cols = self._r(table + 8, '<i')[0]
        rem = lambda x: x - cols * int(x / cols)      # idiv: the remainder takes the dividend's sign
        return (rem(a) - rem(b)) & 0xFFFFFFFF

    def _qsort(self, M, args):
        import functools
        base, n, size, cmp = args
        items = [self.mem.read(base + i * size, size) for i in range(n)]
        scratch = S.POOL + 0x10000

        def c(x, y):
            self.mem.write(scratch, x)
            self.mem.write(scratch + size, y)
            r = M.call(cmp, [scratch, scratch + size]) & 0xFFFFFFFF
            return r - (1 << 32) if r & 0x80000000 else r
        # the CRT's qsort is not stable; equal elements are left in input order here (sorted() is stable)
        items.sort(key=functools.cmp_to_key(c))
        self.mem.write(base, b''.join(items))
        return 0

    # --- DB_LoadXFile's tail (1401F7D00), after the XFile is read ---
    def _w(self, a, fmt, *v):
        self.mem.write(a, struct.pack(fmt, *v))

    def _r(self, a, fmt):
        return struct.unpack(fmt, self.mem.read(a, struct.calcsize(fmt)))

    def run(self):
        # DB_AllocXBlocks (140210960): one allocation per block of the size XFile gives; the XBlock array holds
        # {data, size} per block
        table = S.POOL
        addr, blocks = S.BLOCKS, []
        for size in self.block_sizes:
            blocks.append(addr if size else 0)
            self._w(table + 16 * len(blocks) - 16, '<QI', blocks[-1], size)
            addr += (size + 0x10000 + 0xFFFF) & ~0xFFFF
        self.blocks = blocks
        # the stream state as DB_LoadXFile sets it: block 5 current, its position on the stack's first entry
        self._w(S.BLOCKS_VAR, '<Q', table)
        self._w(S.DELAY_COUNT, '<I', 0)
        self._w(S.STREAM_STACK_DEPTH, '<I', 1)
        for i, b in enumerate(blocks):
            self._w(S.BLOCK_POS + 8 * i, '<Q', b)
        self._w(S.STREAM_POS, '<Q', blocks[5])
        self._w(S.VAR_ASSET_LIST, '<Q', S.ASSET_LIST)
        self._w(S.STREAM_STACK + 8, '<I', 0)
        self._w(S.STREAM_POS_INDEX, '<I', 5)
        self._w(S.BLOCK_POS + 8 * 5, '<Q', 0)
        self._w(S.STREAM_STACK, '<Q', blocks[5])
        M = self.M
        self._read(M, [S.ASSET_LIST, 0x30])
        M.call(S.PUSH_STREAM, [5])
        self._w(0x140E63698, '<Q', S.ASSET_LIST)     # varScriptStringList
        M.call(S.LOAD_SCRIPT_STRINGS, [])
        M.call(S.POP_STREAM, [])
        lst = S.ASSET_LIST
        if self._r(lst + 0x18, '<Q')[0]:                          # dependency names
            count = self._r(lst + 0x10, '<I')[0]
            pos = (self._r(S.STREAM_POS, '<Q')[0] + 3) & ~3
            self._w(S.STREAM_POS, '<Q', pos)
            self._w(lst + 0x18, '<Q', pos)
            if M.call(S.LOAD_STREAM, [1, pos, count * 8]) & 0xFF:
                for k in range(count):
                    self._w(S.VAR_XSTRING, '<Q', pos + 8 * k)
                    M.call(S.LOAD_XSTRING_VAR, [])
        if self._r(lst + 0x28, '<Q')[0]:                          # the assets
            count = self._r(lst + 0x20, '<i')[0]
            pos = (self._r(S.STREAM_POS, '<Q')[0] + 3) & ~3
            self._w(S.STREAM_POS, '<Q', pos)
            self._w(lst + 0x28, '<Q', pos)
            M.call(S.LOAD_STREAM, [1, pos, count << 4])
            for k in range(count):
                a = pos + 16 * k
                self._w(S.VAR_XASSET, '<Q', a)
                if M.call(S.LOAD_STREAM, [0, a, 0x10]) & 0xFF:
                    self._w(S.VAR_XASSET_HEADER, '<Q', a + 8)
                    M.call(S.LOAD_XASSET_HEADER, [])
                t, header = self._r(a, '<I4xQ')
                self.assets.append((t, header))
                if self._r(S.ABORT, '<B')[0]:
                    break
        M.call(S.POP_STREAM, [])
        # the delay stream (blocks 3 and 4), read after the rest
        for k in range(self._r(S.DELAY_COUNT, '<I')[0]):
            p, n = self._r(S.DELAY_ARRAY + 16 * k, '<QI')
            self._read(M, [p, n])
        return self

    def used(self):
        """Bytes of each block the load used (its position against its start)."""
        out = []
        cur = self._r(S.STREAM_POS_INDEX, '<I')[0]
        for i, b in enumerate(self.blocks):
            p = self._r(S.STREAM_POS, '<Q')[0] if i == cur else self._r(S.BLOCK_POS + 8 * i, '<Q')[0]
            out.append(p - b if b and p else 0)
        return out


def main():
    backing = image(sys.argv[1])
    for path in sys.argv[2:]:
        with open(path, 'rb') as f:
            kind, data = fastfile.read_zone(f)
        z = ZoneLoad(data, backing).run()
        names = {}
        for t, _ in z.assets:
            n = ASSET_TYPES[t] if t < len(ASSET_TYPES) else str(t)
            names[n] = names.get(n, 0) + 1
        print(f'{path}: {len(z.assets)} assets {names}; read {z.pos:#x} of {len(data):#x}; '
              f'blocks {z.block_sizes} used {z.used()}')


if __name__ == '__main__':
    main()
