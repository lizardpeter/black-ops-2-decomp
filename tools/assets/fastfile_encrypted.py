#!/usr/bin/env python3
"""Reader for encrypted T6 fastfiles: Steam's, community PC zones, and the Xbox 360's.

    fastfile_encrypted.py ZONE.ff [OUT.bin]     prints the header and asset counts; writes the zone data if OUT is given

fastfile.py reads the Store's plain containers. These differ in two ways (docs/assets/zones.md, "Encrypted containers"):

- an authentication header follows the 12-byte header in signed files (`TAff0100`): `PHEEBs71`, 4 bytes, the zone's
  name (32 bytes) and an RSA signature (256), 300 bytes in all. `TAffu100` files made by community tools have none, and
  their zone name, which the cipher needs, is the file's own name;
- each block is Salsa20-encrypted. The IVs come from a table of 800 entries of 20 bytes, filled with the zone's name
  (each character four times, repeating). Block k of stream s (blocks take the four streams in turn) uses the first
  8 bytes of entry (4k + s) % 800; the SHA-1 of its decrypted bytes is then XORed into entry (4(k + 1) + s) % 800.

From the Xbox 360 client (CoDMP_X360): DB_AuthLoad_Init 82418B78, DB_AuthLoad_GetIV 82418900, DB_AuthLoad_AnalyzeData
82418668, DB_AuthLoad_AddChecksum 82418728. PC files are little-endian, version 147; console files are big-endian,
version 146. The signature is not checked.
"""
import collections
import hashlib
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fastfile  # noqa: E402
import zone as zones  # noqa: E402

# PC: as published by OpenAssetTools (ZoneConstantsT6.h); not located in the PC exes, checked by every block of the
# zones read. Xbox 360: the bytes DB_AuthLoad_Init stores, which OpenAssetTools' constant equals.
KEY_PC = bytes.fromhex("641d8a2fe31d3aa63622bbc9ce8587229d42b0f8ed9b924130bf88b65edc50be")
KEY_XENON = bytes.fromhex("0e50f49f412317096038665622dd091332a209ba0a05a00e1377cedb0a3cb1d3")
AUTH_MAGIC = b"PHEEBs71"
AUTH_SIZE = 300
STREAMS, ENTRIES, ENTRY = 4, 800, 20

# g_assetNames of CoDMP_X360: the PC's types with pixelshader after material and texturelist after glasses.
_material, _glasses = zones.ASSET_TYPES.index("material") + 1, zones.ASSET_TYPES.index("glasses") + 1
XENON_ASSET_TYPES = (zones.ASSET_TYPES[:_material] + ["pixelshader"] + zones.ASSET_TYPES[_material:_glasses]
                     + ["texturelist"] + zones.ASSET_TYPES[_glasses:])


def _salsa20_block(state):
    x = list(state)
    m = 0xFFFFFFFF
    for _ in range(10):
        for group in ((0, 4, 8, 12), (5, 9, 13, 1), (10, 14, 2, 6), (15, 3, 7, 11),
                      (0, 1, 2, 3), (5, 6, 7, 4), (10, 11, 8, 9), (15, 12, 13, 14)):
            a, b, c, d = group
            for to, p, q, r in ((b, a, d, 7), (c, b, a, 9), (d, c, b, 13), (a, d, c, 18)):
                v = (x[p] + x[q]) & m
                x[to] ^= (v << r | v >> 32 - r) & m
    return struct.pack("<16I", *((p + q) & m for p, q in zip(x, state)))


def _salsa20_python(key: bytes, iv: bytes, data: bytes) -> bytes:
    c, k, n = struct.unpack("<4I", b"expand 32-byte k"), struct.unpack("<8I", key), struct.unpack("<2I", iv)
    out = bytearray()
    for i in range(0, len(data), 64):
        t = i // 64
        state = (c[0], *k[:4], c[1], *n, t & 0xFFFFFFFF, t >> 32, c[2], *k[4:], c[3])
        part = data[i:i + 64]
        out += bytes(p ^ q for p, q in zip(part, _salsa20_block(state)))
    return bytes(out)


try:  # pycryptodome when it is installed: maps are tens of megabytes
    from Crypto.Cipher import Salsa20

    def salsa20(key: bytes, iv: bytes, data: bytes) -> bytes:
        return Salsa20.new(key, nonce=iv).encrypt(data)
except ImportError:
    salsa20 = _salsa20_python


class IVTable:
    def __init__(self, name: bytes):
        if not name:
            raise fastfile.FastFileError("the zone's name is empty")
        self.table = bytearray(b"".join(bytes([name[i % len(name)]]) * 4 for i in range(ENTRIES * ENTRY // 4)))
        self.block = 0

    def iv(self) -> bytes:
        at = self.block % ENTRIES * ENTRY
        return bytes(self.table[at:at + 8])

    def add(self, plain: bytes):
        at = (self.block + STREAMS) % ENTRIES * ENTRY
        for i, b in enumerate(hashlib.sha1(plain).digest()):
            self.table[at + i] ^= b
        self.block += 1


def read_zone(data: bytes, name: str) -> dict:
    """Decrypt and inflate a whole fastfile. `name` is the zone's name (the file's stem), used when the file has no
    authentication header. Returns {name, order ('<' or '>'), signed, data}."""
    magic, version = data[:8], data[8:12]
    order = {b"\x93\0\0\0": "<", b"\0\0\0\x92": ">"}.get(bytes(version))
    if magic not in (b"TAff0100", b"TAffu100") or order is None:
        raise fastfile.FastFileError(f"not an encrypted T6 fastfile this reads: {magic!r}, version {version.hex()}")
    signed, pos = magic == b"TAff0100", 12
    if signed:
        if data[12:20] != AUTH_MAGIC:
            raise fastfile.FastFileError("no authentication header")
        name = data[24:56].split(b"\0")[0].decode("latin-1")
        pos += AUTH_SIZE
    key, ivs, out = KEY_PC if order == "<" else KEY_XENON, IVTable(name.encode("latin-1")), []
    while True:
        if pos % fastfile.RING > fastfile.RING - 4:
            pos += fastfile.RING - pos % fastfile.RING
        if pos + 4 > len(data):
            raise fastfile.FastFileError(f"block {ivs.block}: file ends without the zero-length terminator")
        length = struct.unpack_from(order + "I", data, pos)[0]
        pos += 4
        if length == 0:
            break
        if length > 0x8000 or pos + length > len(data):
            raise fastfile.FastFileError(f"block {ivs.block}: length {length:#x}")
        plain = salsa20(key, ivs.iv(), data[pos:pos + length])
        pos += length
        inflater = zlib.decompressobj(-15)
        try:
            part = inflater.decompress(plain, fastfile.MAX_BLOCK_OUT + 1)
        except zlib.error as error:
            raise fastfile.FastFileError(f"block {ivs.block}: {error} (wrong zone name {name!r}?)") from None
        if not inflater.eof or len(part) > fastfile.MAX_BLOCK_OUT:
            raise fastfile.FastFileError(f"block {ivs.block}: not one complete deflate stream")
        out.append(part)
        ivs.add(plain)
    result = b"".join(out)
    if len(result) < fastfile.XFILE_SIZE:
        raise fastfile.FastFileError("zone data shorter than the XFile header")
    size = struct.unpack_from(order + "I", result)[0]
    if size != len(result) - fastfile.XFILE_SIZE:
        raise fastfile.FastFileError(f"XFile.size {size} but {len(result) - fastfile.XFILE_SIZE} bytes follow it")
    return {"name": name, "order": order, "signed": signed, "data": result}


def read_asset_list(data: bytes, order: str) -> dict:
    """The XAssetList in the 32-bit layout both the x86 and the Xbox 360 zones use (server and CoDMP_X360: 0x18 bytes)."""
    types = zones.ASSET_TYPES if order == "<" else XENON_ASSET_TYPES
    pos = fastfile.XFILE_SIZE
    string_count, _, depend_count, _, count, _ = struct.unpack_from(order + "6I", data, pos)
    pos += 0x18

    def strings(n):
        nonlocal pos
        pointers = struct.unpack_from(f"{order}{n}I", data, pos)
        pos += 4 * n
        found = []
        for p in pointers:
            if p == 0:
                found.append(None)
                continue
            if p != zones.PTR_INLINE:
                raise zones.ZoneError(f"string pointer {p:#x} is not inline")
            end = data.index(b"\0", pos)
            found.append(data[pos:end].decode("latin-1"))
            pos = end + 1
        return found

    script_strings, depends = strings(string_count), strings(depend_count)
    entries = []
    for i in range(count):
        kind, header = struct.unpack_from(order + "II", data, pos + 8 * i)
        if kind >= len(types):
            raise zones.ZoneError(f"asset {i}: type {kind}")
        entries.append((types[kind], header))
    return {"scriptStrings": script_strings, "depends": depends, "assets": entries, "assetsEnd": pos + 8 * count}


def main(argv: list[str]) -> int:
    if len(argv) not in (2, 3):
        print(__doc__, file=sys.stderr)
        return 2
    path = Path(argv[1])
    zone = read_zone(path.read_bytes(), path.stem)
    listing = read_asset_list(zone["data"], zone["order"])
    print(f"{path.name}: {zone['name']}, {'x86' if zone['order'] == '<' else 'Xbox 360'}, "
          f"{'signed' if zone['signed'] else 'unsigned'}, {len(zone['data'])} bytes, {len(listing['assets'])} assets")
    for kind, n in collections.Counter(kind for kind, _ in listing["assets"]).most_common():
        print(f"  {n:6d}  {kind}")
    if len(argv) == 3:
        Path(argv[2]).write_bytes(zone["data"])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
