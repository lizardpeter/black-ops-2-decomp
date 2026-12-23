#!/usr/bin/env python3
"""Image packs (`.ipak`): the files streamed images live in (docs/assets/images.md).

    python3 tools/assets/ipak.py <base.ipak path or https URL> [--list] [--part <key hex>]

A pack is a header, a section table, an index section and a data section:

- header (IPakHeader, 16 bytes): magic `IPAK` (0x4950414B), version (`& 0xFFFF0000` must be 0x50000), the file's
  size, the section count. The Store's IPak_AddPackfile (1405FD040) checks these and needs a type 1 (index) and a
  type 2 (data) section.
- section (IPakSection, 16 bytes): type, file offset, size, item count.
- index (IPakIndexEntry, 16 bytes each, sorted by key): key u64, offset u32 (from the data section's start), size
  u32 (bits 0-27 the byte count; IPak_BuildAdjacencyInfo, server 00921B30, takes `size & 0xFFFFFFF` and bit 31 as
  "compressed", which no entry of base.ipak sets). An image part's key is `(image.hash << 32) | part.hash`
  (the same function, and IPak_CompareImagePartHashes 00921A60, which orders parts by it).
- a part's data is chunks: a 128-byte IPakDataChunkHeader, then its commands' data, then padding to the next 128
  bytes. The header's first word holds the command count in bits 24-31 and, in bits 0-23, where the chunk's output
  starts in the part; each of the 31 command words holds a size in bits 0-23 and a kind in bits 24-31: 1 LZO1X
  (lzo.py), 0 stored, anything else (0xCF in base.ipak) padding that produces nothing. *From the data, not yet from
  code*: the Store's chunk reader isn't located; every part this reads must account for itself (decode_part checks
  each chunk's output offset and that the chunks end exactly at the part's end), and the IWI inside must have the
  size its own header gives (iwi.py).

A source is a local path or an https URL read with range requests (R2 serves base.ipak; the importer reads the
game's own file).
"""
import struct
import sys
import urllib.request
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import lzo  # noqa: E402

MAGIC = 0x4950414B
VERSION = 0x50000
SECTION_INDEX, SECTION_DATA = 1, 2
CHUNK_HEADER = 0x80
CMD_LZO, CMD_STORED = 1, 0


class IPakError(ValueError):
    pass


class Source:
    """Byte ranges of a local file or an https URL."""

    def __init__(self, where):
        self.where = str(where)
        self.url = self.where.startswith(('http://', 'https://'))
        if not self.url:
            self.f = open(self.where, 'rb')

    def read(self, offset, size):
        if size <= 0:
            return b''
        if not self.url:
            self.f.seek(offset)
            data = self.f.read(size)
        else:
            req = urllib.request.Request(self.where, headers={'Range': f'bytes={offset}-{offset + size - 1}',
                                                           'User-Agent': 'black-ops-2-decomp/ipak'})
            with urllib.request.urlopen(req) as r:
                data = r.read()
        if len(data) != size:
            raise IPakError(f'{self.where}: read {len(data)} of {size} bytes at {offset:#x}')
        return data


class IPak:
    def __init__(self, where):
        self.src = Source(where)
        magic, version, size, count = struct.unpack('<4I', self.src.read(0, 16))
        if magic != MAGIC:
            raise IPakError(f'{where}: not an ipak (magic {magic:#x})')
        if version & 0xFFFF0000 != VERSION:
            raise IPakError(f'{where}: version {version:#x}, expected {VERSION:#x}')
        self.size = size
        self.sections = {}
        for i in range(count):
            t, off, sz, items = struct.unpack('<4I', self.src.read(16 + 16 * i, 16))
            self.sections.setdefault(t, (off, sz, items))
        if SECTION_INDEX not in self.sections or SECTION_DATA not in self.sections:
            raise IPakError(f'{where}: needs an index and a data section')
        off, sz, items = self.sections[SECTION_INDEX]
        raw = self.src.read(off, 16 * items)
        self.index = {}
        for i in range(items):
            key, o, s = struct.unpack_from('<QII', raw, 16 * i)
            self.index[key] = (o, s)
        self.data_offset = self.sections[SECTION_DATA][0]

    @staticmethod
    def key(image_hash, part_hash):
        return ((image_hash & 0xFFFFFFFF) << 32) | (part_hash & 0xFFFFFFFF)

    def raw_part(self, key):
        """The part's stored bytes (its chunks), or None if the pack has no such key."""
        e = self.index.get(key)
        if e is None:
            return None
        off, size = e
        if size >> 31:
            raise IPakError(f'{key:#x}: entry marked compressed as a whole; not seen in any pack yet')
        return self.src.read(self.data_offset + off, size & 0xFFFFFFF)

    def part(self, key):
        raw = self.raw_part(key)
        return None if raw is None else decode_part(raw)


def decode_part(raw):
    """A part's output: each chunk's commands, LZO1X or stored, in order. Checks that each chunk's output offset
    (header bits 0-23) is where the output stands and that the chunks end exactly at the part's end, where the last
    chunk's padding may be missing (OpenAssetTools leaves it out)."""
    out = bytearray()
    p = 0
    while p < len(raw):
        if p + CHUNK_HEADER > len(raw):
            raise IPakError(f'chunk header at {p:#x} runs past the part ({len(raw):#x})')
        words = struct.unpack_from('<32I', raw, p)
        count, start = words[0] >> 24, words[0] & 0xFFFFFF
        if count > 31:
            raise IPakError(f'chunk at {p:#x}: {count} commands')
        q = p + CHUNK_HEADER
        first = True
        for w in words[1:1 + count]:
            size, kind = w & 0xFFFFFF, w >> 24
            data = raw[q:q + size]
            if len(data) != size:
                raise IPakError(f'command at {q:#x} runs past the part')
            q += size
            if kind not in (CMD_LZO, CMD_STORED):
                continue                    # padding: produces nothing
            if first and start != len(out) & 0xFFFFFF:
                raise IPakError(f'chunk at {p:#x} says its output starts at {start:#x}, output is at {len(out):#x}')
            first = False
            out += lzo.decompress(data) if kind == CMD_LZO else data
        p = (q + CHUNK_HEADER - 1) & ~(CHUNK_HEADER - 1)
    if (p + CHUNK_HEADER - 1) & ~(CHUNK_HEADER - 1) != (len(raw) + CHUNK_HEADER - 1) & ~(CHUNK_HEADER - 1):
        raise IPakError(f'chunks end at {p:#x}, the part at {len(raw):#x}')
    return bytes(out)


def main():
    import argparse
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('pack')
    ap.add_argument('--list', action='store_true')
    ap.add_argument('--part')
    a = ap.parse_args()
    pak = IPak(a.pack)
    print(f'{a.pack}: {len(pak.index)} parts; sections {pak.sections}')
    if a.list:
        for k, (o, s) in sorted(pak.index.items()):
            print(f'{k:016X} {o:#x} {s & 0xFFFFFFF}')
    if a.part:
        data = pak.part(int(a.part, 16))
        print(f'{a.part}: {len(data)} bytes, starts {data[:16].hex()}')


if __name__ == '__main__':
    main()
