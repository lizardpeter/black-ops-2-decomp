#!/usr/bin/env python3
"""tools/assets/fastfile_encrypted.py: the cipher against an ECRYPT vector, and small made-up zones in
every container it reads, written here by the inverse of the rules in docs/assets/zones.md. No game file is needed."""
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "assets"))
import fastfile  # noqa: E402
import fastfile_encrypted as ff  # noqa: E402


def build(order, signed, name, blocks=900):
    types = ff.zones.ASSET_TYPES if order == "<" else ff.XENON_ASSET_TYPES
    body = struct.pack(order + "6I", 1, 0xFFFFFFFF, 0, 0, 2, 0xFFFFFFFF) + struct.pack(order + "I", 0xFFFFFFFF) + b"tag\0"
    body += struct.pack(order + "4I", types.index("techset"), 0xFFFFFFFF, types.index("zbarrier"), 0xFFFFFFFF)
    body += bytes(i * 7 & 0xFF for i in range(blocks * 64 - len(body) - 0x28))
    zone = struct.pack(order + "10I", len(body), *[0] * 9) + body
    out = bytearray((b"TAff0100" if signed else b"TAffu100") + struct.pack(order + "I", 147 if order == "<" else 146))
    if signed:
        out += ff.AUTH_MAGIC + bytes(4) + name.encode().ljust(32, b"\0") + bytes(256)
    ivs = ff.IVTable(name.encode())
    key = ff.KEY_PC if order == "<" else ff.KEY_XENON
    for i in range(0, len(zone), 64):  # more than 800 blocks, so the IV table wraps
        deflate = zlib.compressobj(0, zlib.DEFLATED, -15)
        plain = deflate.compress(zone[i:i + 64]) + deflate.flush()
        out += struct.pack(order + "I", len(plain)) + ff.salsa20(key, ivs.iv(), plain)
        ivs.add(plain)
    return bytes(out + bytes(68)), zone


def main():
    # ECRYPT Salsa20/20, 256-bit key, set 1 vector 0
    want = bytes.fromhex("e3be8fdd8beca2e3ea8ef9475b29a6e7003951e1097a5c38d23b7a5fad9f6844"
                         "b22c97559e2723c7cbbd3fe4fc8d9a0744652a83e72a9c461876af4d7ef1a117")
    key = b"\x80" + bytes(31)
    for cipher in (ff._salsa20_python, ff.salsa20):
        assert cipher(key, bytes(8), bytes(64)) == want
    for order in "<>":
        for signed in (True, False):
            data, zone = build(order, signed, "zm_made_up")
            read = ff.read_zone(data, "wrong" if signed else "zm_made_up")
            assert (read["data"], read["name"], read["order"]) == (zone, "zm_made_up", order)
            listing = ff.read_asset_list(read["data"], order)
            assert [k for k, _ in listing["assets"]] == ["techset", "zbarrier"], listing["assets"]
            assert listing["scriptStrings"] == ["tag"]
            broken = bytearray(data)
            broken[-100] ^= 0xFF
            for bad in (bytes(broken), data[:-90]):
                try:
                    changed = ff.read_zone(bad, "zm_made_up")["data"] != zone
                except fastfile.FastFileError:
                    changed = True
                assert changed
    print("encrypted fastfiles: cipher vector and 4 containers ok")


if __name__ == "__main__":
    main()
