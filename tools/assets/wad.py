#!/usr/bin/env python3
"""Reader for the online WADs, the publisher files a client or host server gets its playlists, leagues and message of
the day from (docs/assets/server-files.md).

  0x00  u32  magic 0x543377AB, in the byte order of the machine it was made for, as are the next three
  0x04  u32  when it was made, Unix time
  0x08  u32  number of entries
  0x0C  u32  the lowest FFOTD (hotfix zone) version it goes with
  0x10       an entry: char name[32], u32 compressed size, u32 size, u32 offset from the file's start;
             always big-endian. Each is a zlib stream

From LiveStorage_ProcessOnlineWAD (server, live/live_storage_pub.cpp), which inflates each into 0x40000 bytes. The local service (Bundle, enhanced/demonware/local_service.cpp) makes them with
a little-endian header.

Usage:  wad.py FILE.wad [OUT-DIR]    lists the entries, and writes them to OUT-DIR if given
"""
import datetime
import struct
import sys
import zlib
from pathlib import Path

MAGIC = 0x543377AB
ENTRY = 0x2C
MAX_SIZE = 0x40000


class WadError(ValueError):
    pass


def read(data: bytes) -> tuple[dict, dict[str, bytes]]:
    """(header, {name: contents})."""
    if len(data) < 0x10:
        raise WadError("shorter than the header")
    order = next((o for o in "><" if struct.unpack_from(o + "I", data)[0] == MAGIC), None)
    if order is None:
        raise WadError(f"not an online WAD: {data[:4].hex()}")
    _, made, count, ffotd = struct.unpack_from(order + "4I", data)
    if 0x10 + count * ENTRY > len(data):
        raise WadError(f"{count} entries don't fit")
    files = {}
    for i in range(count):
        at = 0x10 + i * ENTRY
        name = data[at:at + 32].split(b"\0")[0].decode("ascii")
        packed, size, offset = struct.unpack_from(">3I", data, at + 32)
        if offset + packed > len(data):
            raise WadError(f"{name}: outside the file")
        if size > MAX_SIZE:
            raise WadError(f"{name}: {size:#x} bytes, more than the game has room for")
        inflater = zlib.decompressobj()
        try:
            contents = inflater.decompress(data[offset:offset + packed], size + 1)
        except zlib.error as e:
            raise WadError(f"{name}: {e}") from None
        if len(contents) != size or not inflater.eof:
            raise WadError(f"{name}: not one stream of {size} bytes")
        files[name] = contents
    return {"made": made, "ffotd": ffotd, "order": order}, files


def main(argv: list[str]) -> int:
    if len(argv) not in (2, 3):
        print(__doc__)
        return 2
    header, files = read(Path(argv[1]).read_bytes())
    made = datetime.datetime.fromtimestamp(header["made"], datetime.timezone.utc)
    print(f"{argv[1]}: made {made:%Y-%m-%d %H:%M} UTC, {len(files)} entries")
    for name, contents in files.items():
        print(f"{len(contents):>8,}  {name}")
        if len(argv) == 3:
            if Path(name).name != name or name in ("", ".", ".."):
                raise WadError(f"not a plain file name: {name!r}")
            Path(argv[2]).mkdir(parents=True, exist_ok=True)
            (Path(argv[2]) / name).write_bytes(contents)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
