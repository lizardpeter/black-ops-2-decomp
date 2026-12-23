#!/usr/bin/env python3
"""Reader for T6 fastfile containers: the header, the compressed blocks and the zone data they hold.

docs/assets/zones.md has the format and the code each rule comes from. In short:

  0x00  magic   b"TAff0100" (signed and encrypted, Steam), b"TAffu100" (unsigned, the Store client),
                b"TAsvu100" (unsigned, dedicated server)
  0x08  u32     version: 0x93 (147) on PC and the Store
  0x0C  blocks  u32 length, then that many bytes of raw deflate, inflated on its own into at most 0x8000 bytes;
                a length of 0 ends the file (zero padding follows). The game streams the file through a 512 KB
                ring, so a length never straddles a 0x80000 file offset: when fewer than four bytes are left before
                one, they are skipped (whatever they hold) and the length is read at the boundary. Block data does
                cross boundaries.

Concatenated in file order, the blocks' output is the zone: an XFile header (0x28 bytes, the size of what follows,
the external size and the eight block sizes), then the XAssetList and the assets. Only the unsigned containers are
read here; fastfile_encrypted.py reads the encrypted ones.

Usage:  fastfile.py ZONE.ff [OUT.bin]    prints the header and XFile, and writes the zone data to OUT.bin if given
"""
import struct
import sys
import zlib

MAGIC_UNSIGNED = {b"TAffu100": "client", b"TAsvu100": "server"}
MAGIC_SIGNED = b"TAff0100"
VERSION = 0x93
MAX_BLOCK_OUT = 0x8000   # DB_DecompressIOStream's avail_out
MAX_BLOCK_IN = 0x7FFF    # AdvanceRead's assert: size < 32 KB
RING = 0x80000           # g_load.ioBuffer: 512 KB
XFILE_SIZE = 0x28
XFILE_BLOCKS = 8


class FastFileError(ValueError):
    pass


def read_header(head: bytes) -> tuple[str, int]:
    """Check the 12-byte header (ValidateFileHeader); returns (kind, version)."""
    if len(head) < 12:
        raise FastFileError("file shorter than the 12-byte header")
    magic = head[:8]
    version = struct.unpack_from("<I", head, 8)[0]
    if magic == MAGIC_SIGNED:
        raise FastFileError("signed fastfile (TAff0100): decrypt it first")
    if magic not in MAGIC_UNSIGNED:
        raise FastFileError(f"not a T6 fastfile: magic {magic!r}")
    if version != VERSION:
        swapped = struct.unpack(">I", struct.pack("<I", version))[0]
        if swapped == VERSION:
            raise FastFileError(f"version {VERSION} in big-endian order: a console fastfile")
        raise FastFileError(f"version {version}, expected {VERSION}")
    return MAGIC_UNSIGNED[magic], version


def iter_blocks(stream):
    """Yield each block's inflated bytes from a binary stream positioned after the 12-byte header."""
    index = 0
    offset = 12
    while True:
        if offset % RING > RING - 4:  # AdvanceRead: a length that would straddle the ring's end starts the next lap
            skip = RING - offset % RING
            if len(stream.read(skip)) != skip:
                raise FastFileError(f"block {index}: file ends inside the ring padding")
            offset += skip
        raw = stream.read(4)
        if len(raw) < 4:
            raise FastFileError(f"block {index}: file ends without the zero-length terminator")
        length = struct.unpack("<I", raw)[0]
        if length == 0:
            rest = stream.read()
            if rest.strip(b"\0"):
                raise FastFileError("non-zero bytes after the terminator")
            return
        if length > MAX_BLOCK_IN:
            raise FastFileError(f"block {index}: length {length:#x} over {MAX_BLOCK_IN:#x}")
        data = stream.read(length)
        if len(data) != length:
            raise FastFileError(f"block {index}: truncated")
        offset += 4 + length
        inflater = zlib.decompressobj(-15)
        out = inflater.decompress(data, MAX_BLOCK_OUT + 1)
        if not inflater.eof or inflater.unconsumed_tail or len(out) > MAX_BLOCK_OUT:
            raise FastFileError(f"block {index}: not one complete deflate stream of at most {MAX_BLOCK_OUT:#x} bytes")
        if len(inflater.unused_data) >= 4:  # DB_DecompressIOStream asserts avail_in < 4
            raise FastFileError(f"block {index}: {len(inflater.unused_data)} bytes left after the deflate stream")
        index += 1
        yield out


def parse_xfile(data: bytes) -> dict:
    size, external_size, *blocks = struct.unpack_from("<10I", data, 0)
    return {"size": size, "externalSize": external_size, "blockSize": blocks}


def read_zone(stream) -> tuple[str, bytes]:
    """Read a whole unsigned fastfile; returns (kind, zone data) after checking the XFile size."""
    kind, _ = read_header(stream.read(12))
    data = b"".join(iter_blocks(stream))
    if len(data) < XFILE_SIZE:
        raise FastFileError("zone data shorter than the XFile header")
    xfile = parse_xfile(data)
    if xfile["size"] != len(data) - XFILE_SIZE:
        raise FastFileError(f"XFile.size {xfile['size']} but {len(data) - XFILE_SIZE} bytes follow it")
    return kind, data


def main(argv: list[str]) -> int:
    if len(argv) not in (2, 3):
        print(__doc__, file=sys.stderr)
        return 2
    with open(argv[1], "rb") as f:
        kind, data = read_zone(f)
    xfile = parse_xfile(data)
    print(f"{argv[1]}: {kind} fastfile, version {VERSION}, {len(data)} bytes of zone data")
    print(f"  XFile size {xfile['size']}, externalSize {xfile['externalSize']}, blockSize {xfile['blockSize']}")
    if len(argv) == 3:
        with open(argv[2], "wb") as out:
            out.write(data)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
