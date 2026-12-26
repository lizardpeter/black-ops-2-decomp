#!/usr/bin/env python3
"""Checks tools/assets/wad.py on online WADs made to the layout in its header, with the first 16 bytes in
either byte order and the table big-endian."""
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "assets"))
import wad  # noqa: E402

FILES = {"motd-mp-english.json": b'{ "version": 1 }', "playlists_mp.info": b"version 80\r\n" * 900, "empty": b""}


def build(order, files=FILES, **changes):
    offset, table, body = 0x10 + 0x2C * len(files), b"", b""
    for name, contents in files.items():
        packed = zlib.compress(contents)
        size = changes.get("size", len(contents))
        table += struct.pack(">32s3I", name.encode(), len(packed), size, offset + len(body))
        body += packed
    head = struct.pack(order + "4I", changes.get("magic", wad.MAGIC), 1352000000, changes.get("count", len(files)), 5)
    return head + table + body


def refused(data):
    try:
        wad.read(data)
    except wad.WadError:
        return True
    return False


for order in "><":
    header, files = wad.read(build(order))
    assert files == FILES, order
    assert header == {"made": 1352000000, "ffotd": 5, "order": order}, header
assert refused(b"") and refused(build(">", magic=1)) and refused(build(">", count=1000))
assert refused(build(">")[:-4]), "a cut file"
assert refused(build(">", {"a": b"abc"}, size=2)) and refused(build(">", {"a": b"abc"}, size=4)), "a wrong size"
assert refused(build(">", {"a": b"\0" * (wad.MAX_SIZE + 1)})), "more than the game has room for"
print("wad.py ok")
