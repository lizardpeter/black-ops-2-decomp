#!/usr/bin/env python3
"""Checks tools/assets/fastfile.py and zone.py on synthetic Store zones built to the rules in docs/assets/zones.md:
blocks inflated independently, a length straddling a 0x80000 file offset read at the boundary, the zero terminator,
the XFile size, and the x64 XAssetList with inline strings and an unaligned asset array. Real zones are checked by
running the readers over the uploaded files (docs/assets.md)."""
import io
import random
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "assets"))
import fastfile  # noqa: E402
import zone  # noqa: E402


def deflate(data: bytes) -> bytes:
    # Stored deflate (level 0): the output is the input plus 5 bytes, so block sizes can be steered exactly.
    c = zlib.compressobj(0, zlib.DEFLATED, -15)
    return c.compress(data) + c.flush()


def build_zone(rng: random.Random) -> bytes:
    strings = [b"tag_origin", b"", b"j_spine4"]
    asset_types = [5, 4, 6, 33]
    body = bytearray(struct.pack("<I4xQI4xQI4xQ", len(strings) + 1, 0xFFFFFFFF, 0, 0, len(asset_types), 0xFFFFFFFF))
    body += struct.pack("<Q", 0)                                # a null script string
    body += b"".join(struct.pack("<Q", 0xFFFFFFFF) for _ in strings)
    for s in strings:
        body += s + b"\0"
    for t in asset_types:
        body += struct.pack("<I", t) + b"\xCD" * 4 + struct.pack("<Q", 0xFFFFFFFF)
    body += bytes(rng.getrandbits(8) for _ in range(700_000))    # asset data, incompressible
    xfile = struct.pack("<10I", len(body), 0, *([0] * 8))
    return xfile + bytes(body)


def build_file(data: bytes, rng: random.Random) -> tuple[bytes, bool]:
    out = bytearray(b"TAffu100" + struct.pack("<I", 0x93))
    pos, straddled = 0, False
    while pos < len(data):
        if len(out) % fastfile.RING > fastfile.RING - 4:
            gap = fastfile.RING - len(out) % fastfile.RING
            out += bytes(rng.getrandbits(8) | 1 for _ in range(gap))   # leftovers, not zeros
            straddled = True
        size = rng.randint(0x4000, 0x7F00)
        # End the first block that reaches the ring's end two bytes before it, so the next length straddles it.
        room = fastfile.RING - 2 - (len(out) % fastfile.RING) - 4 - 5
        if not straddled and 0 < room <= 0x7F00 and room < size + 0x4000:
            size = room
        chunk = data[pos:pos + size]
        packed = deflate(chunk)
        out += struct.pack("<I", len(packed)) + packed
        pos += len(chunk)
    if len(out) % fastfile.RING > fastfile.RING - 4:
        out += bytes(fastfile.RING - len(out) % fastfile.RING)
    return bytes(out) + struct.pack("<I", 0) + bytes(0x40), straddled


def main() -> int:
    rng = random.Random(147)
    data = build_zone(rng)
    file, straddled = build_file(data, rng)
    assert straddled, "the test file has no length at a ring boundary"
    kind, out = fastfile.read_zone(io.BytesIO(file))
    assert kind == "client" and out == data, "zone data differs"
    z = zone.read_asset_list(out)
    assert z["scriptStrings"] == [None, "tag_origin", "", "j_spine4"], z["scriptStrings"]
    assert [k for k, _ in z["assets"]] == ["xmodel", "xanim", "material", "fx"], z["assets"]
    for bad, message in ((b"TAff0100" + file[8:], "signed"), (file[:8] + struct.pack(">I", 0x93) + file[12:], "console")):
        try:
            fastfile.read_zone(io.BytesIO(bad))
        except fastfile.FastFileError as error:
            assert message in str(error), error
        else:
            raise AssertionError(f"{message} file accepted")
    print(f"fastfile and zone readers: ok ({len(file)} bytes, a length read at a ring boundary)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
